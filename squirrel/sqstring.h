/*  see copyright notice in squirrel.h */
#ifndef _SQSTRING_H_
#define _SQSTRING_H_

inline SQHash _hashstr(const char *s, size_t l)
{
  uint64_t result = 14695981039346656037LU;
  size_t step = (l>>5)+1;  /* if string is too long, don't hash all its chars */

  for (; l>=step; l-=step)
    result = (result ^ s[l-1]) * 1099511628211LU;
  return result;
}

class SQIntegerString
{
    char digits[sizeof("-9223372036854775808") - 1];
    size_t start = sizeof(digits);

public:
    explicit SQIntegerString(SQInteger i) {
        SQUnsignedInteger u = i < 0 ? SQUnsignedInteger(0) - SQUnsignedInteger(i) : SQUnsignedInteger(i);
        do {
            digits[--start] = char('0' + u % 10);
            u /= 10;
        } while (u);
        if (i < 0)
            digits[--start] = '-';
    }

    const char *data() const { return digits + start; }
    size_t size() const { return sizeof(digits) - start; }
};

struct SQString : public SQRefCounted
{
    SQString(){}
    ~SQString(){}
public:
    static SQString *Create(SQSharedState *ss, const char *, SQInteger len = -1 );
    SQInteger Next(const SQObjectPtr &refpos, SQObjectPtr &outkey, SQObjectPtr &outval);
    void Release();
    SQSharedState *_sharedstate;
    SQString *_next; //chain for the string table
    SQInteger _len;
    SQHash _hash;
    char _val[1];
};



#endif //_SQSTRING_H_
