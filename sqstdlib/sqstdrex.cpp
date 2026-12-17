/* see copyright notice in squirrel.h */
#include <squirrel.h>
#include <string.h>
#include <ctype.h>
#include <setjmp.h>
#include "sqstdrex.h"
#include <sq_char_class.h>

#define SQREX_DEBUG 0

#if SQREX_DEBUG
#include <stdio.h>

static const char *g_nnames[] =
{
    "NONE","OP_GREEDY",   "OP_OR",
    "OP_EXPR","OP_NOCAPEXPR","OP_DOT",   "OP_CLASS",
    "OP_CCLASS","OP_NCLASS","OP_RANGE","OP_CHAR",
    "OP_EOL","OP_BOL","OP_WB","OP_MB"
};

#endif

#define SQ_MAX_CHAR 0xFF

#define OP_GREEDY       (SQ_MAX_CHAR+1) // * + ? {n}
#define OP_OR           (SQ_MAX_CHAR+2)
#define OP_EXPR         (SQ_MAX_CHAR+3) //parentesis ()
#define OP_NOCAPEXPR    (SQ_MAX_CHAR+4) //parentesis (?:)
#define OP_DOT          (SQ_MAX_CHAR+5)
#define OP_CLASS        (SQ_MAX_CHAR+6)
#define OP_CCLASS       (SQ_MAX_CHAR+7)
#define OP_NCLASS       (SQ_MAX_CHAR+8) //negates class the [^
#define OP_RANGE        (SQ_MAX_CHAR+9)
//#define OP_CHAR       (SQ_MAX_CHAR+10)
#define OP_EOL          (SQ_MAX_CHAR+11)
#define OP_BOL          (SQ_MAX_CHAR+12)
#define OP_WB           (SQ_MAX_CHAR+13)
#define OP_MB           (SQ_MAX_CHAR+14) //match balanced

#define SQREX_SYMBOL_ANY_CHAR ('.')
#define SQREX_SYMBOL_GREEDY_ONE_OR_MORE ('+')
#define SQREX_SYMBOL_GREEDY_ZERO_OR_MORE ('*')
#define SQREX_SYMBOL_GREEDY_ZERO_OR_ONE ('?')
#define SQREX_SYMBOL_BRANCH ('|')
#define SQREX_SYMBOL_END_OF_STRING ('$')
#define SQREX_SYMBOL_BEGINNING_OF_STRING ('^')
#define SQREX_SYMBOL_ESCAPE_CHAR ('\\')


typedef int SQRexNodeType;

typedef struct tagSQRexNode{
    SQRexNodeType type;
    bool useContinuation;
    SQInteger left;
    SQInteger right;
    SQInteger next;

    bool isByte() const {
        return next == -1 && (type <= SQ_MAX_CHAR || type == OP_DOT || type == OP_CLASS
            || type == OP_NCLASS || type == OP_CCLASS);
    }
}SQRexNode;

// one committed repetition of a greedy quantifier: where it ended and which
// of the atom's alternative matches (in leftmost-first order) was taken
typedef struct tagSQRexRep{
    const char *pos;
    SQInteger k; // Negative counts extra empty first solutions.

    SQInteger solution() const { return k < 0 ? 0 : k; }
}SQRexRep;

struct SQRexByteSet {
    unsigned char bits[32];

    void add(unsigned int c) { bits[c >> 3] |= 1u << (c & 7); }
    void addRange(unsigned int lo, unsigned int hi) {
        unsigned int first = lo >> 3, last = hi >> 3;
        unsigned int lower = 0xffu << (lo & 7);
        unsigned int upper = 0xffu >> (7 - (hi & 7));
        if(first == last)
            bits[first] |= lower & upper;
        else {
            bits[first] |= lower;
            bits[last] |= upper;
            memset(bits + first + 1, 0xff, last - first - 1);
        }
    }
    bool contains(unsigned char c) const { return (bits[c >> 3] & (1u << (c & 7))) != 0; }
};

struct SQRex{
    SQAllocContext _alloc_ctx;
    const char *_eol;
    const char *_bol;
    const char *_p;
    SQInteger _first;
    SQRexNode *_nodes;
    const SQRexNode *_body;
    SQRexByteSet *_classes;
    SQInteger _nclasses;
    bool _anchored;
    const char *_skipThrough;
    SQInteger _nallocated;
    SQInteger _nsize;
    SQInteger _depth;
    SQInteger _nsubexpr;
    SQRexMatch *_matches;
    SQRexRep *_greedyreps; // scratch stack of repetition states shared by nested greedy frames
    SQInteger _greedyalloc;
    SQInteger _greedyused;
    SQRexMatch *_capsnaps; // scratch stack of capture snapshots shared by nested greedy frames
    SQInteger _capsnapalloc;
    SQInteger _capsnapused;
    SQInteger _steps;  // step budget left in the current match call
    SQBool _aborted;   // budget or memory exhausted, the match is unwinding
    jmp_buf *_jmpbuf;
    const char **_error;
};

// per-call step budget: runaway backtracking is cut off instead of hanging
// the game. The quadratic term keeps parity with the previous engine, whose
// failed unanchored searches with a leading quantifier were O(len^2); the cap
// bounds the worst-case abort latency to a few seconds.
static SQInteger sqstd_rex_stepbudget(SQInteger len)
{
    SQInteger quad = len < 8192 ? len * len : 8192 * 8192;
    return 1000000 + 64 * len + 4 * quad;
}

static SQInteger sqstd_rex_list(SQRex *exp);
static void sqstd_rex_error(SQRex *exp, const char *error);

#define SQREX_MAX_NODES 2000

static SQInteger sqstd_rex_newnode(SQRex *exp, SQRexNodeType type)
{
    if(exp->_nsize >= SQREX_MAX_NODES)
        sqstd_rex_error(exp, "pattern too complex");
    SQRexNode n;
    n.type = type;
    n.useContinuation = false;
    n.next = n.right = n.left = -1;
    if(type == OP_CLASS || type == OP_NCLASS)
        exp->_nclasses++;
    if(type == OP_EXPR)
        n.right = exp->_nsubexpr++;
    if(exp->_nallocated < (exp->_nsize + 1)) {
        SQInteger oldsize = exp->_nallocated;
        exp->_nallocated *= 2;
        exp->_nodes = (SQRexNode *)sq_realloc(exp->_alloc_ctx,exp->_nodes, oldsize * sizeof(SQRexNode) ,exp->_nallocated * sizeof(SQRexNode));
    }
    exp->_nodes[exp->_nsize++] = n;
    SQInteger newid = exp->_nsize - 1;
    return (SQInteger)newid;
}

static void sqstd_rex_error(SQRex *exp,const char *error)
{
    if(exp->_error) *exp->_error = error;
    longjmp(*exp->_jmpbuf,-1);
}

static void sqstd_rex_expect(SQRex *exp, SQInteger n){
    if((*exp->_p) != n)
        sqstd_rex_error(exp, "expected paren");
    exp->_p++;
}

static SQInteger sqstd_rex_charclass(SQRex *exp,SQInteger classid)
{
    SQInteger n = sqstd_rex_newnode(exp,OP_CCLASS);
    exp->_nodes[n].left = classid;
    return n;
}

static SQInteger sqstd_rex_charnode(SQRex *exp,SQBool isclass)
{
    char t;
    if(*exp->_p == SQREX_SYMBOL_ESCAPE_CHAR) {
        exp->_p++;
        switch(*exp->_p) {
            case 'n': exp->_p++; return sqstd_rex_newnode(exp,'\n');
            case 't': exp->_p++; return sqstd_rex_newnode(exp,'\t');
            case 'r': exp->_p++; return sqstd_rex_newnode(exp,'\r');
            case 'f': exp->_p++; return sqstd_rex_newnode(exp,'\f');
            case 'v': exp->_p++; return sqstd_rex_newnode(exp,'\v');
            case 'a': case 'A': case 'w': case 'W': case 's': case 'S':
            case 'd': case 'D': case 'x': case 'X': case 'c': case 'C':
            case 'p': case 'P': case 'l': case 'u':
                {
                t = *exp->_p; exp->_p++;
                return sqstd_rex_charclass(exp,t);
                }
            case 'm':
                {
                     if(isclass) sqstd_rex_error(exp,"balanced match in character class");
                     exp->_p++;
                     if(*exp->_p == '\0') sqstd_rex_error(exp,"balanced chars expected");
                     char cb = *exp->_p; //cb = character begin match
                     exp->_p++;
                     if(*exp->_p == '\0') sqstd_rex_error(exp,"balanced chars expected");
                     char ce = *exp->_p; //ce = character end match
                     exp->_p++; //points to the next char to be parsed
                     if ( cb == ce ) sqstd_rex_error(exp,"open/close char can't be the same");
                     SQInteger node =  sqstd_rex_newnode(exp,OP_MB);
                     exp->_nodes[node].left = cb;
                     exp->_nodes[node].right = ce;
                     return node;
                }
            case 0:
                sqstd_rex_error(exp,"letter expected for argument of escape sequence");
                break;
            case '1': case '2': case '3': case '4': case '5':
            case '6': case '7': case '8': case '9':
                // PCRE backreference syntax; reject it instead of silently
                // matching a literal digit
                if(!isclass)
                    sqstd_rex_error(exp,"backreferences are not supported");
                [[fallthrough]];
            case 'b':
            case 'B':
                if(!isclass) {
                    SQInteger node = sqstd_rex_newnode(exp,OP_WB);
                    exp->_nodes[node].left = *exp->_p;
                    exp->_p++;
                    return node;
                }
                [[fallthrough]];
            default:
                t = *exp->_p; exp->_p++;
                return sqstd_rex_newnode(exp,(unsigned char)t);
        }
    }
    else if(sq_iscntrl(*exp->_p)) {

        sqstd_rex_error(exp,"letter expected");
    }
    t = *exp->_p; exp->_p++;
    return sqstd_rex_newnode(exp,(unsigned char)t);
}
static SQInteger sqstd_rex_class(SQRex *exp)
{
    SQInteger ret = -1;
    SQInteger first = -1,chain;
    if(*exp->_p == SQREX_SYMBOL_BEGINNING_OF_STRING){
        ret = sqstd_rex_newnode(exp,OP_NCLASS);
        exp->_p++;
    }else ret = sqstd_rex_newnode(exp,OP_CLASS);

    if(*exp->_p == ']') sqstd_rex_error(exp,"empty class");
    chain = ret;
    while(*exp->_p != ']' && *exp->_p != '\0') {
        if(*exp->_p == '-' && first != -1){
            exp->_p++;
            if(*exp->_p == ']') sqstd_rex_error(exp,"unfinished range");
            SQInteger lo = exp->_nodes[first].type;
            // Reuse the pending lower endpoint's slot.
            exp->_nsize--;
            sqstd_rex_charnode(exp,SQTrue);
            SQInteger hi = exp->_nodes[first].type;
            if(lo > SQ_MAX_CHAR || hi > SQ_MAX_CHAR)
                sqstd_rex_error(exp,"cannot use character classes in ranges");
            if(lo > hi) sqstd_rex_error(exp,"invalid range");
            exp->_nodes[first].type = OP_RANGE;
            exp->_nodes[first].left = lo;
            exp->_nodes[first].right = hi;
            exp->_nodes[chain].next = first;
            chain = first;
            first = -1;
        }
        else{
            if(first!=-1){
                SQInteger c = first;
                exp->_nodes[chain].next = c;
                chain = c;
                first = sqstd_rex_charnode(exp,SQTrue);
            }
            else{
                first = sqstd_rex_charnode(exp,SQTrue);
            }
        }
    }
    if(*exp->_p == '\0') sqstd_rex_error(exp,"unterminated character class");
    if(first!=-1){
        SQInteger c = first;
        exp->_nodes[chain].next = c;
    }
    /* hack? */
    exp->_nodes[ret].left = exp->_nodes[ret].next;
    exp->_nodes[ret].next = -1;
    return ret;
}

static SQInteger sqstd_rex_parsenumber(SQRex *exp)
{
    SQInteger ret = *exp->_p-'0';
    SQInteger positions = 10;
    exp->_p++;
    while(sq_isdigit(*exp->_p)) {
        ret = ret*10+(*exp->_p++-'0');
        if(positions==1000000000) sqstd_rex_error(exp,"overflow in numeric constant");
        positions *= 10;
    };
    return ret;
}

static SQInteger sqstd_rex_element(SQRex *exp)
{
    if(++exp->_depth > 200) sqstd_rex_error(exp, "pattern exceeds maximum allowed nesting depth");
    SQInteger ret = -1;
    switch(*exp->_p)
    {
    case '(': {
        SQInteger expr;
        exp->_p++;


        if(*exp->_p =='?') {
            exp->_p++;
            sqstd_rex_expect(exp,':');
            expr = sqstd_rex_newnode(exp,OP_NOCAPEXPR);
        }
        else
            expr = sqstd_rex_newnode(exp,OP_EXPR);
        SQInteger newn = sqstd_rex_list(exp);
        exp->_nodes[expr].left = newn;
        ret = expr;
        sqstd_rex_expect(exp,')');
              }
              break;
    case '[':
        exp->_p++;
        ret = sqstd_rex_class(exp);
        sqstd_rex_expect(exp,']');
        break;
    case SQREX_SYMBOL_END_OF_STRING: exp->_p++; ret = sqstd_rex_newnode(exp,OP_EOL);break;
    case SQREX_SYMBOL_ANY_CHAR: exp->_p++; ret = sqstd_rex_newnode(exp,OP_DOT);break;
    default:
        ret = sqstd_rex_charnode(exp,SQFalse);
        break;
    }


    SQBool isgreedy = SQFalse;
    unsigned short p0 = 0, p1 = 0;
    switch(*exp->_p){
        case SQREX_SYMBOL_GREEDY_ZERO_OR_MORE: p0 = 0; p1 = 0xFFFF; exp->_p++; isgreedy = SQTrue; break;
        case SQREX_SYMBOL_GREEDY_ONE_OR_MORE: p0 = 1; p1 = 0xFFFF; exp->_p++; isgreedy = SQTrue; break;
        case SQREX_SYMBOL_GREEDY_ZERO_OR_ONE: p0 = 0; p1 = 1; exp->_p++; isgreedy = SQTrue; break;
        case '{':
            exp->_p++;
            {
                if(!sq_isdigit(*exp->_p)) sqstd_rex_error(exp,"number expected");
                SQInteger n = sqstd_rex_parsenumber(exp);
                if(n > 0xFFFE) sqstd_rex_error(exp,"quantifier value too large");
                p0 = (unsigned short)n;
            }
            /*******************************/
            switch(*exp->_p) {
        case '}':
            p1 = p0; exp->_p++;
            break;
        case ',':
            exp->_p++;
            p1 = 0xFFFF;
            if(sq_isdigit(*exp->_p)){
                SQInteger n = sqstd_rex_parsenumber(exp);
                if(n > 0xFFFE) sqstd_rex_error(exp,"quantifier value too large");
                p1 = (unsigned short)n;
            }
            sqstd_rex_expect(exp,'}');
            if(p0 > p1) sqstd_rex_error(exp,"invalid quantifier range: min > max");
            break;
        default:
            sqstd_rex_error(exp,", or } expected");
            }
            /*******************************/
            isgreedy = SQTrue;
            break;

    }
    if(isgreedy) {
        // a '?' after a quantifier is PCRE lazy-match syntax; reject it instead
        // of silently treating the '?' as a literal or a nested quantifier
        if(*exp->_p == SQREX_SYMBOL_GREEDY_ZERO_OR_ONE)
            sqstd_rex_error(exp,"lazy quantifiers are not supported");
        SQInteger nnode = sqstd_rex_newnode(exp,OP_GREEDY);
        exp->_nodes[nnode].left = ret;
        exp->_nodes[nnode].right = ((SQInteger)p0<<16)|p1;
        if(p1 == 1) {
            // Nested scratch must unwind before the tail.
            SQInteger i = ret;
            for(; i < nnode; i++) {
                const SQRexNode &inner = exp->_nodes[i];
                if(inner.type == OP_GREEDY && !inner.useContinuation && !exp->_nodes[inner.left].isByte())
                    break;
            }
            exp->_nodes[nnode].useContinuation = i == nnode;
        }
        ret = nnode;
    }

    if((*exp->_p != SQREX_SYMBOL_BRANCH) && (*exp->_p != ')') && (*exp->_p != SQREX_SYMBOL_GREEDY_ZERO_OR_MORE) && (*exp->_p != SQREX_SYMBOL_GREEDY_ONE_OR_MORE) && (*exp->_p != '\0')) {
        SQInteger nnode = sqstd_rex_element(exp);
        exp->_nodes[ret].next = nnode;
    }

    exp->_depth--;
    return ret;
}

static SQInteger sqstd_rex_list(SQRex *exp)
{
    SQInteger ret;
    if(*exp->_p == SQREX_SYMBOL_BEGINNING_OF_STRING) {
        exp->_p++;
        ret = sqstd_rex_newnode(exp,OP_BOL);
        if(*exp->_p && *exp->_p != ')' && *exp->_p != SQREX_SYMBOL_BRANCH) {
            SQInteger body = sqstd_rex_element(exp);
            exp->_nodes[ret].next = body;
        }
    }
    else ret = sqstd_rex_element(exp);

    if(*exp->_p == SQREX_SYMBOL_BRANCH) {
        SQInteger temp,tright;
        exp->_p++;
        temp = sqstd_rex_newnode(exp,OP_OR);
        exp->_nodes[temp].left = ret;
        tright = sqstd_rex_list(exp);
        exp->_nodes[temp].right = tright;
        ret = temp;
    }
    return ret;
}

static SQBool sqstd_rex_matchcclass(SQInteger cclass,char c)
{
    switch(cclass) {
    case 'a': return sq_isalpha(c)?SQTrue:SQFalse;
    case 'A': return !sq_isalpha(c)?SQTrue:SQFalse;
    case 'w': return (sq_isalnum(c) || c == '_')?SQTrue:SQFalse;
    case 'W': return (!sq_isalnum(c) && c != '_')?SQTrue:SQFalse;
    case 's': return sq_isspace(c)?SQTrue:SQFalse;
    case 'S': return !sq_isspace(c)?SQTrue:SQFalse;
    case 'd': return sq_isdigit(c)?SQTrue:SQFalse;
    case 'D': return !sq_isdigit(c)?SQTrue:SQFalse;
    case 'x': return sq_isxdigit(c)?SQTrue:SQFalse;
    case 'X': return !sq_isxdigit(c)?SQTrue:SQFalse;
    case 'c': return sq_iscntrl(c)?SQTrue:SQFalse;
    case 'C': return !sq_iscntrl(c)?SQTrue:SQFalse;
    case 'p': return sq_ispunct(c)?SQTrue:SQFalse;
    case 'P': return !sq_ispunct(c)?SQTrue:SQFalse;
    case 'l': return sq_islower(c)?SQTrue:SQFalse;
    case 'u': return sq_isupper(c)?SQTrue:SQFalse;
    }
    return SQFalse; /*cannot happen*/
}

static SQBool sqstd_rex_isword(char c)
{
    return (sq_isalnum(c) || c == '_') ? SQTrue : SQFalse;
}

static void sqstd_rex_compileclasses(SQRex *exp)
{
    if(!exp->_nclasses)
        return;
    size_t bytes = exp->_nclasses * sizeof(SQRexByteSet);
    exp->_classes = (SQRexByteSet *)sq_malloc(exp->_alloc_ctx, bytes);
    if(!exp->_classes)
        sqstd_rex_error(exp, "out of memory");
    memset(exp->_classes, 0, bytes);
    SQInteger index = 0;
    for(SQInteger i = 0; i < exp->_nsize; i++) {
        SQRexNode &node = exp->_nodes[i];
        if(node.type != OP_CLASS && node.type != OP_NCLASS)
            continue;
        SQRexByteSet &set = exp->_classes[index];
        for(SQInteger j = node.left; j != -1; j = exp->_nodes[j].next) {
            const SQRexNode &item = exp->_nodes[j];
            if(item.type == OP_RANGE)
                set.addRange((unsigned int)item.left, (unsigned int)item.right);
            else if(item.type == OP_CCLASS) {
                for(int c = 0; c <= SQ_MAX_CHAR; c++)
                    if(sqstd_rex_matchcclass(item.left, (char)c))
                        set.add(c);
            }
            else
                set.add(item.type);
        }
        node.left = index++;
    }
}

static bool sqstd_rex_anchored(const SQRex *exp, SQInteger id)
{
    const SQRexNode &node = exp->_nodes[id];
    switch(node.type) {
    case OP_BOL: return true;
    case OP_OR: return sqstd_rex_anchored(exp, node.left) && sqstd_rex_anchored(exp, node.right);
    case OP_EXPR:
    case OP_NOCAPEXPR: return sqstd_rex_anchored(exp, node.left);
    case OP_GREEDY: return (node.right >> 16) != 0 && sqstd_rex_anchored(exp, node.left);
    default: return false;
    }
}

// special values for SQRexCont::capture
#define SQREX_CAPTURE_NONE (-1)
#define SQREX_CAPTURE_ENUM (-2) // terminal frame: count/skip atom solutions
#define SQREX_CAPTURE_EOL  (-3) // terminal frame: succeed only at end of input

struct SQRexCont {
    SQInteger capture; // capture to close when this frame is reached, or a special value
    SQInteger nodeid;  // node chain to match next, -1 if none
    SQRexCont *outer;
};

static const char *sqstd_rex_matchchain(SQRex *exp, SQInteger nodeid, const char *str, SQRexCont *cont);

// deterministic single nodes: consume input at str or fail, no alternatives
static const char *sqstd_rex_matchsingle(SQRex *exp, SQRexNode *node, const char *str)
{
    SQRexNodeType type = node->type;
    switch(type) {
    case OP_WB: {
        SQBool isWordBoundary;
        if(str == exp->_bol) {
            isWordBoundary = (str < exp->_eol && sqstd_rex_isword(*str)) ? SQTrue : SQFalse;
        } else if(str == exp->_eol) {
            isWordBoundary = sqstd_rex_isword(*(str-1));
        } else {
            isWordBoundary = (sqstd_rex_isword(*str) != sqstd_rex_isword(*(str-1))) ? SQTrue : SQFalse;
        }
        return (node->left == 'b') ? (isWordBoundary ? str : NULL) : (isWordBoundary ? NULL : str);
    }
    case OP_BOL:
        if(str == exp->_bol) return str;
        return NULL;
    case OP_EOL:
        if(str == exp->_eol) return str;
        return NULL;
    case OP_DOT:
        if (str == exp->_eol) return NULL;
        return str + 1;
    case OP_NCLASS:
    case OP_CLASS:
        if (str == exp->_eol) return NULL;
        if(exp->_classes[node->left].contains(*str) == (type == OP_CLASS))
            return str + 1;
        return NULL;
    case OP_CCLASS:
        if (str == exp->_eol) return NULL;
        if(sqstd_rex_matchcclass(node->left,*str))
            return str + 1;
        return NULL;
    case OP_MB:
        {
            SQInteger cb = node->left; //char that opens a balanced expression
            if(str == exp->_eol || *str != cb) return NULL; // string doesnt start with open char
            SQInteger ce = node->right; //char that closes a balanced expression
            SQInteger nesting = 1;
            const char *streol = exp->_eol;
            while (++str < streol) {
              if (--exp->_steps < 0) {
                  exp->_aborted = SQTrue;
                  return NULL;
              }
              if (*str == ce) {
                if (--nesting == 0) {
                    return ++str;
                }
              }
              else if (*str == cb) nesting++;
            }
        }
        return NULL; // string ends out of balance
    default: /* char */
        if (str == exp->_eol) return NULL;
        if((unsigned char)*str != node->type) return NULL;
        return str + 1;
    }
}

// capture slots used by a subtree; group ids are assigned in parse order, so
// the slots of a subtree form the contiguous range [lo, hi)
static void sqstd_rex_capturerange(SQRex *exp, SQInteger nodeid, SQInteger *lo, SQInteger *hi)
{
    while(nodeid != -1) {
        SQRexNode *node = &exp->_nodes[nodeid];
        switch(node->type) {
        case OP_EXPR:
            if(node->right < *lo) *lo = node->right;
            if(node->right + 1 > *hi) *hi = node->right + 1;
            sqstd_rex_capturerange(exp, node->left, lo, hi);
            break;
        case OP_NOCAPEXPR:
        case OP_GREEDY:
            sqstd_rex_capturerange(exp, node->left, lo, hi);
            break;
        case OP_OR:
            sqstd_rex_capturerange(exp, node->left, lo, hi);
            sqstd_rex_capturerange(exp, node->right, lo, hi);
            break;
        default: // OP_CLASS/OP_NCLASS chains and plain nodes contain no groups
            break;
        }
        nodeid = node->next;
    }
}

// caps the repetition-state scratch (16 bytes per entry); the budget limits
// work, this limits peak memory for complex atoms repeated over huge inputs
#define SQREX_MAX_GREEDY_REPS (1<<20)

static SQBool sqstd_rex_growreps(SQRex *exp, SQInteger need)
{
    if(need > SQREX_MAX_GREEDY_REPS) {
        exp->_aborted = SQTrue;
        return SQFalse;
    }
    if(need <= exp->_greedyalloc)
        return SQTrue;
    SQInteger newalloc = exp->_greedyalloc > 0 ? exp->_greedyalloc : 64;
    while(newalloc < need) newalloc *= 2;
    SQRexRep *p = exp->_greedyreps
        ? (SQRexRep *)sq_realloc(exp->_alloc_ctx, exp->_greedyreps,
            exp->_greedyalloc * sizeof(SQRexRep), newalloc * sizeof(SQRexRep))
        : (SQRexRep *)sq_malloc(exp->_alloc_ctx, newalloc * sizeof(SQRexRep));
    if(!p) {
        exp->_aborted = SQTrue; // out of memory: fail the whole match safely
        return SQFalse;
    }
    exp->_greedyreps = p;
    exp->_greedyalloc = newalloc;
    return SQTrue;
}

// reserve ncap capture-snapshot slots from the shared arena; returns the base
// index (access via exp->_capsnaps + base, re-derived after any recursion that
// may have grown the arena). Returns -1 on abort.
static SQInteger sqstd_rex_reservesnap(SQRex *exp, SQInteger ncap)
{
    SQInteger base = exp->_capsnapused;
    SQInteger need = base + ncap;
    if(need > exp->_capsnapalloc) {
        if(need > SQREX_MAX_GREEDY_REPS) {
            exp->_aborted = SQTrue;
            return -1;
        }
        SQInteger newalloc = exp->_capsnapalloc > 0 ? exp->_capsnapalloc : 64;
        while(newalloc < need) newalloc *= 2;
        SQRexMatch *p = exp->_capsnaps
            ? (SQRexMatch *)sq_realloc(exp->_alloc_ctx, exp->_capsnaps,
                exp->_capsnapalloc * sizeof(SQRexMatch), newalloc * sizeof(SQRexMatch))
            : (SQRexMatch *)sq_malloc(exp->_alloc_ctx, newalloc * sizeof(SQRexMatch));
        if(!p) {
            exp->_aborted = SQTrue;
            return -1;
        }
        exp->_capsnaps = p;
        exp->_capsnapalloc = newalloc;
    }
    exp->_capsnapused = need;
    return base;
}

// release large scratch stacks at the end of a match call; small ones are
// kept so typical patterns don't reallocate on every call
static void sqstd_rex_shrinkreps(SQRex *exp)
{
    if(exp->_greedyalloc > 4096) {
        sq_free(exp->_alloc_ctx, exp->_greedyreps, exp->_greedyalloc * sizeof(SQRexRep));
        exp->_greedyreps = NULL;
        exp->_greedyalloc = 0;
    }
    if(exp->_capsnapalloc > 4096) {
        sq_free(exp->_alloc_ctx, exp->_capsnaps, exp->_capsnapalloc * sizeof(SQRexMatch));
        exp->_capsnaps = NULL;
        exp->_capsnapalloc = 0;
    }
}

struct SQRexEnum : SQRexCont {
    SQInteger skip;
    const char *start;
    uint64_t seen;
};

static const char *sqstd_rex_atomsolution(SQRex *exp, SQInteger atom, const char *str, SQInteger k)
{
    SQRexEnum endc = {{SQREX_CAPTURE_ENUM, -1, NULL}, k, str, 0};
    return sqstd_rex_matchchain(exp, atom, str, &endc);
}

static const char *sqstd_rex_matchcont(SQRex *exp, SQRexCont *cont, const char *str)
{
    if(!cont)
        return str;
    if(cont->capture == SQREX_CAPTURE_ENUM) {
        SQRexEnum *enumeration = static_cast<SQRexEnum *>(cont);
        // Equal endpoints leave the same suffix.
        size_t length = str - enumeration->start;
        if(length < 64) {
            uint64_t bit = uint64_t(1) << length;
            if(enumeration->seen & bit)
                return NULL;
            enumeration->seen |= bit;
        }
        if(enumeration->skip > 0) {
            enumeration->skip--;
            return NULL;
        }
        return str;
    }
    if(cont->capture == SQREX_CAPTURE_EOL)
        return str == exp->_eol ? str : NULL;
    if(cont->capture != SQREX_CAPTURE_NONE) {
        SQRexMatch *m = &exp->_matches[cont->capture];
        SQInteger oldlen = m->len;
        m->len = str - m->begin;
        const char *r = sqstd_rex_matchchain(exp, cont->nodeid, str, cont->outer);
        if(!r)
            m->len = oldlen;
        return r;
    }
    return sqstd_rex_matchchain(exp, cont->nodeid, str, cont->outer);
}

// Greedy repetition as an explicit-stack depth-first search: each committed
// repetition records where it ended and which atom solution it took, so on a
// tail failure the last repetition can switch to the atom's next alternative
// (not just drop a repetition). Keeps the leftmost-greedy order of a fully
// recursive matcher while the C stack stays bounded by pattern size.
static const char *sqstd_rex_matchgreedy(SQRex *exp, SQRexNode *node, const char *str, SQRexCont *cont)
{
    SQInteger p0 = (node->right >> 16)&0x0000FFFF, p1 = node->right&0x0000FFFF;
    const SQInteger maxrep = p1 == 0xFFFF ? INTPTR_MAX : p1;

    // Byte counts determine the tail without a stack.
    // The last capture may be an empty iteration.
    SQRexNode *atomn = &exp->_nodes[node->left];
    while(atomn->type == OP_NOCAPEXPR && atomn->next == -1)
        atomn = &exp->_nodes[atomn->left];
    SQRexNode *body = atomn;
    if(atomn->type == OP_EXPR && atomn->next == -1) {
        body = &exp->_nodes[atomn->left];
        while(body->type == OP_NOCAPEXPR && body->next == -1)
            body = &exp->_nodes[body->left];
    }
    // Optional bytes need only one partition.
    const bool optionalByte = body->type == OP_GREEDY && body->next == -1
        && body->right == 1 && exp->_nodes[body->left].isByte();
    if(optionalByte) {
        body = &exp->_nodes[body->left];
        p0 = 0;
    }
    if(body->isByte()) {
        SQInteger fastcap = atomn->type == OP_EXPR ? atomn->right : -1;
        atomn = body;
        SQInteger cnt = 0;
        const char *s = str;
        while(cnt < maxrep) {
            const char *r = sqstd_rex_matchsingle(exp, atomn, s);
            if(!r)
                break;
            s = r;
            cnt++;
        }
        // Later starts share the tested repetition ends.
        if(cnt < maxrep && node == exp->_body)
            exp->_skipThrough = s;
        exp->_steps -= cnt;
        if(exp->_steps < 0)
            exp->_aborted = SQTrue;
        const char *savebegin = NULL;
        SQInteger savelen = 0;
        if(fastcap != -1) {
            savebegin = exp->_matches[fastcap].begin;
            savelen = exp->_matches[fastcap].len;
        }
        if(cnt > p0 && node->next != -1 && atomn->type <= SQ_MAX_CHAR) {
            int next = exp->_nodes[node->next].type;
            if(next <= SQ_MAX_CHAR && next != atomn->type)
                p0 = cnt;
        }
        for(; cnt >= p0 && !exp->_aborted; cnt--) {
            if(fastcap != -1) {
                if(optionalByte && cnt < maxrep) {
                    // The final iteration matched empty.
                    exp->_matches[fastcap].begin = str + cnt;
                    exp->_matches[fastcap].len = 0;
                } else {
                    exp->_matches[fastcap].begin = cnt > 0 ? str + (cnt - 1) : savebegin;
                    exp->_matches[fastcap].len = cnt > 0 ? 1 : savelen;
                }
            }
            const char *r = (node->next != -1)
                ? sqstd_rex_matchchain(exp, node->next, str + cnt, cont)
                : sqstd_rex_matchcont(exp, cont, str + cnt);
            if(r)
                return r;
        }
        if(fastcap != -1) { // no repetition count matched: restore the slot
            exp->_matches[fastcap].begin = savebegin;
            exp->_matches[fastcap].len = savelen;
        }
        return NULL;
    }

    if(node->useContinuation) {
        SQRexCont tail = { SQREX_CAPTURE_NONE, node->next, cont };
        const char *r = sqstd_rex_matchchain(exp, node->left, str, &tail);
        if(r || p0 || exp->_aborted)
            return r;
        return sqstd_rex_matchchain(exp, node->next, str, cont);
    }

    // repetition states live in a scratch stack shared with nested greedy
    // frames; growth may move it, so re-derive the pointer after any recursion
    SQInteger base = exp->_greedyused;
    auto push = [exp](const char *pos, SQInteger k) {
        if(!sqstd_rex_growreps(exp, exp->_greedyused + 1))
            return false;
        exp->_greedyreps[exp->_greedyused++] = {pos, k};
        return true;
    };

    // snapshot the capture slots of the atom subtree: rolled back on failure,
    // replayed to match the committed repetitions on success. The snapshot
    // lives in a shared arena reused across probes and nested frames; growth
    // may move it, so address it by index and re-derive the pointer on use.
    SQInteger caplo = exp->_nsubexpr, caphi = 0;
    sqstd_rex_capturerange(exp, node->left, &caplo, &caphi);
    SQInteger ncap = caphi > caplo ? caphi - caplo : 0;
    SQInteger snapbase = -1;
    if(ncap > 0) {
        snapbase = sqstd_rex_reservesnap(exp, ncap);
        if(snapbase < 0)
            return NULL; // aborted
        memcpy(exp->_capsnaps + snapbase, exp->_matches + caplo, ncap * sizeof(SQRexMatch));
    }

    SQInteger cnt = 0;      // committed repetitions
    const char *cur = str;  // end of the last committed repetition
    SQBool dirty = SQFalse; // backtracked: captures no longer match the commits
    const char *result = NULL;
    enum { ST_EXTEND, ST_TAIL, ST_BACKTRACK } st = ST_EXTEND;

    while(!exp->_aborted) {
        if(st == ST_EXTEND) {
            // greedily commit repetitions, first atom solution each time; the
            // state slot is claimed only after the atom matched, so a final
            // failing iteration is not counted against the scratch cap
            while(cnt < maxrep) {
                const char *r = sqstd_rex_atomsolution(exp, node->left, cur, 0);
                if(!r)
                    break;
                SQInteger nextCount = r == cur && cnt < p0 ? p0 + (p0 < maxrep) : cnt + 1;
                if(!push(r, cnt + 1 - nextCount))
                    break;
                cnt = nextCount;
                if(r == cur)
                    break;
                cur = r;
            }
            st = ST_TAIL;
        }
        else if(st == ST_TAIL) {
            if(cnt >= p0) {
                // the probe matches the whole remaining pattern (tail groups are
                // disjoint from atom groups, so stale atom captures can't leak)
                const char *r = (node->next != -1)
                    ? sqstd_rex_matchchain(exp, node->next, cur, cont)
                    : sqstd_rex_matchcont(exp, cont, cur);
                if(r) {
                    result = r;
                    break;
                }
            }
            st = ST_BACKTRACK;
        }
        else { // ST_BACKTRACK: switch the last repetition to the atom's next solution
            if(cnt == 0)
                break;
            SQRexRep &last = exp->_greedyreps[exp->_greedyused-1];
            SQInteger k = last.solution() + 1;
            const SQInteger extra = last.k < 0 ? -last.k : 0;
            if(last.k < 0)
                last.k++;
            else
                exp->_greedyused--;
            const char *start = exp->_greedyused > base ? exp->_greedyreps[exp->_greedyused-1].pos : str;
            const char *r = sqstd_rex_atomsolution(exp, node->left, start, k);
            dirty = SQTrue;
            if(r) {
                if(!push(r, k))
                    break;
                cur = r;
                st = r == start && cnt > p0 ? ST_TAIL : ST_EXTEND;
            } else {
                // Identical empty copies share exhausted alternatives.
                if(extra)
                    exp->_greedyused--;
                cnt -= extra + 1;
                // Dropping empty iterations leaves the same tail.
                st = cur == start ? ST_BACKTRACK : ST_TAIL;
                cur = start;
            }
        }
    }

    if(exp->_aborted)
        result = NULL;
    if(snapbase >= 0) {
        if(result && dirty) {
            // rebuild atom captures for the committed solution path
            memcpy(exp->_matches + caplo, exp->_capsnaps + snapbase, ncap * sizeof(SQRexMatch));
            const char *rp = str;
            SQInteger end = exp->_greedyused;
            for(SQInteger i = base; i < end && !exp->_aborted; i++)
                rp = sqstd_rex_atomsolution(exp, node->left, rp, exp->_greedyreps[i].solution());
            if(exp->_aborted)
                result = NULL;
        }
        else if(!result) {
            memcpy(exp->_matches + caplo, exp->_capsnaps + snapbase, ncap * sizeof(SQRexMatch));
        }
        exp->_capsnapused = snapbase;
    }
    exp->_greedyused = base;
    return result;
}

static const char *sqstd_rex_matchchain(SQRex *exp, SQInteger nodeid, const char *str, SQRexCont *cont)
{
    if(exp->_aborted || --exp->_steps < 0) {
        exp->_aborted = SQTrue;
        return NULL;
    }
    while(nodeid != -1) {
        SQRexNode *node = &exp->_nodes[nodeid];
        switch(node->type) {
        case OP_GREEDY:
            return sqstd_rex_matchgreedy(exp, node, str, cont);
        case OP_OR: {
            SQRexCont c;
            c.capture = -1; c.nodeid = node->next; c.outer = cont;
            const char *r = sqstd_rex_matchchain(exp, node->left, str, &c);
            if(r) return r;
            // left branch failed and unwound its captures; try the right one
            return sqstd_rex_matchchain(exp, node->right, str, &c);
        }
        case OP_EXPR:
        case OP_NOCAPEXPR: {
            SQInteger capture = (node->type == OP_EXPR) ? node->right : -1;
            const char *oldbegin = NULL;
            SQInteger oldlen = 0;
            if(capture != -1) {
                SQRexMatch *m = &exp->_matches[capture];
                oldbegin = m->begin; oldlen = m->len;
                m->begin = str;
            }
            // the group close (recording the capture length) is a continuation
            // frame, so it happens exactly when the group body has matched
            SQRexCont c;
            c.capture = capture; c.nodeid = node->next; c.outer = cont;
            const char *r = sqstd_rex_matchchain(exp, node->left, str, &c);
            if(!r && capture != -1) {
                exp->_matches[capture].begin = oldbegin;
                exp->_matches[capture].len = oldlen;
            }
            return r;
        }
        default:
            str = sqstd_rex_matchsingle(exp, node, str);
            if(!str) return NULL;
            nodeid = node->next;
            break;
        }
    }
    return sqstd_rex_matchcont(exp, cont, str);
}

/* public api */
SQRex *sqstd_rex_compile(SQAllocContext alloc_ctx, const char *pattern,const char **error)
{
    SQRex * volatile exp = (SQRex *)sq_malloc(alloc_ctx, sizeof(SQRex)); // "volatile" is needed for setjmp()
    exp->_alloc_ctx = alloc_ctx;
    exp->_eol = exp->_bol = NULL;
    exp->_p = pattern;
    exp->_nallocated = (SQInteger)strlen(pattern) * sizeof(char);
    if(exp->_nallocated < 4) exp->_nallocated = 4;
    if(exp->_nallocated > SQREX_MAX_NODES) exp->_nallocated = SQREX_MAX_NODES;
    exp->_nodes = (SQRexNode *)sq_malloc(alloc_ctx, exp->_nallocated * sizeof(SQRexNode));
    exp->_classes = NULL;
    exp->_nclasses = 0;
    exp->_nsize = 0;
    exp->_depth = 0;
    exp->_matches = 0;
    exp->_greedyreps = NULL;
    exp->_greedyalloc = 0;
    exp->_greedyused = 0;
    exp->_capsnaps = NULL;
    exp->_capsnapalloc = 0;
    exp->_capsnapused = 0;
    exp->_steps = 0;
    exp->_aborted = SQFalse;
    exp->_nsubexpr = 0;
    exp->_first = sqstd_rex_newnode(exp,OP_EXPR);
    exp->_error = error;
    jmp_buf env;
    exp->_jmpbuf = &env;
    if(setjmp(env) == 0) {
        SQInteger res = sqstd_rex_list(exp);
        exp->_nodes[exp->_first].left = res;
        if(*exp->_p!='\0')
            sqstd_rex_error(exp,"unexpected character");
#if SQREX_DEBUG
        {
            SQInteger nsize,i;
            SQRexNode *t;
            nsize = exp->_nsize;
            t = &exp->_nodes[0];
            printf("\n");
            for(i = 0;i < nsize; i++) {
                if(exp->_nodes[i].type>SQ_MAX_CHAR)
                    printf("[%02d] %10s ", (SQInt32)i,g_nnames[exp->_nodes[i].type-SQ_MAX_CHAR]);
                else
                    printf("[%02d] %10c ", (SQInt32)i,exp->_nodes[i].type);
                printf("left %02d right %02d next %02d\n", (SQInt32)exp->_nodes[i].left, (SQInt32)exp->_nodes[i].right, (SQInt32)exp->_nodes[i].next);
            }
            printf("\n");
        }
#endif
        sqstd_rex_compileclasses(exp);
        exp->_body = &exp->_nodes[res];
        exp->_anchored = sqstd_rex_anchored(exp, res);
        exp->_matches = (SQRexMatch *) sq_malloc(alloc_ctx, exp->_nsubexpr * sizeof(SQRexMatch));
        memset(exp->_matches,0,exp->_nsubexpr * sizeof(SQRexMatch));
    }
    else{
        sqstd_rex_free(exp);
        return NULL;
    }
    exp->_jmpbuf = NULL;
    return exp;
}

void sqstd_rex_free(SQRex *exp)
{
    if(exp) {
        if(exp->_classes) sq_free(exp->_alloc_ctx, exp->_classes, exp->_nclasses * sizeof(SQRexByteSet));
        if(exp->_nodes) sq_free(exp->_alloc_ctx, exp->_nodes,exp->_nallocated * sizeof(SQRexNode));
        if(exp->_matches) sq_free(exp->_alloc_ctx, exp->_matches,exp->_nsubexpr * sizeof(SQRexMatch));
        if(exp->_greedyreps) sq_free(exp->_alloc_ctx, exp->_greedyreps,exp->_greedyalloc * sizeof(SQRexRep));
        if(exp->_capsnaps) sq_free(exp->_alloc_ctx, exp->_capsnaps,exp->_capsnapalloc * sizeof(SQRexMatch));
        sq_free(exp->_alloc_ctx, exp, sizeof(SQRex));
    }
}

static void sqstd_rex_beginmatch(SQRex *exp, const char *bol, const char *eol)
{
    exp->_bol = bol;
    exp->_eol = eol;
    exp->_greedyused = 0;
    exp->_capsnapused = 0;
    exp->_steps = sqstd_rex_stepbudget(eol - bol);
    exp->_aborted = SQFalse;
    memset(exp->_matches, 0, exp->_nsubexpr * sizeof(SQRexMatch));
}

SQBool sqstd_rex_match(SQRex* exp,const char* text)
{
    return sqstd_rex_matchrange(exp, text, text + strlen(text));
}

SQBool sqstd_rex_matchrange(SQRex *exp, const char *text, const char *end)
{
    sqstd_rex_beginmatch(exp, text, end);
    // end-of-input is a continuation frame, so alternation and quantifiers
    // backtrack when a shorter candidate does not cover the whole string
    SQRexCont endc;
    endc.capture = SQREX_CAPTURE_EOL;
    endc.nodeid = -1;
    endc.outer = NULL;
    const char *res = sqstd_rex_matchchain(exp, exp->_first, text, &endc);
    sqstd_rex_shrinkreps(exp);
    return res != NULL ? SQTrue : SQFalse;
}

static const char *sqstd_rex_firstbalanced(const SQRexNode &node, const char *begin, const char *end)
{
    const char *first = NULL;
    SQInteger closes = 0;
    while(end > begin) {
        --end;
        if(*end == node.right)
            closes++;
        else if(*end == node.left && closes > 0) {
            closes--;
            first = end;
        }
    }
    return first;
}

SQBool sqstd_rex_searchrange(SQRex* exp,const char* text_begin,const char* text_end,const char** out_begin, const char** out_end)
{
    const char *cur = NULL;
    if(text_begin > text_end) {
        exp->_aborted = SQFalse; // an invalid range is a plain no-match
        return SQFalse;
    }
    sqstd_rex_beginmatch(exp, text_begin, text_end);
    // like Python/PCRE, the empty position at the end of the range is a valid
    // match start, so anchors and possibly-empty patterns can match there
    const SQRexNode &first = *exp->_body;
    const int prefix = first.type == OP_MB ? (unsigned char)first.left : first.type;
    const bool balanced = first.type == OP_MB && first.next == -1;
    const char *probe = text_begin;
    for(;;) {
        if(prefix <= SQ_MAX_CHAR) {
            probe = (const char *)memchr(probe, prefix, text_end - probe);
            if(!probe)
                break;
        }
        exp->_skipThrough = probe;
        cur = sqstd_rex_matchchain(exp, exp->_first, probe, NULL);
        if(cur || exp->_aborted || exp->_anchored || exp->_skipThrough == text_end)
            break;
        probe = exp->_skipThrough + 1;
        if(balanced) {
            // An unmatched opener can contain balanced pairs.
            exp->_steps -= text_end - probe;
            if(exp->_steps < 0) {
                exp->_aborted = SQTrue;
                break;
            }
            probe = sqstd_rex_firstbalanced(first, probe, text_end);
            if(!probe)
                break;
        }
    }
    sqstd_rex_shrinkreps(exp);
    if(cur == NULL)
        return SQFalse;
    if(out_begin) *out_begin = probe;
    if(out_end) *out_end = cur;
    return SQTrue;
}

SQBool sqstd_rex_matchaborted(SQRex* exp)
{
    return exp->_aborted;
}

SQBool sqstd_rex_search(SQRex* exp,const char* text, const char** out_begin, const char** out_end)
{
    return sqstd_rex_searchrange(exp,text,text + strlen(text),out_begin,out_end);
}

SQInteger sqstd_rex_getsubexpcount(SQRex* exp)
{
    return exp->_nsubexpr;
}

SQBool sqstd_rex_getsubexp(SQRex* exp, SQInteger n, SQRexMatch *subexp)
{
    if( n<0 || n >= exp->_nsubexpr) return SQFalse;
    *subexp = exp->_matches[n];
    return SQTrue;
}

