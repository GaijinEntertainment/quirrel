// Sqrat: altered version by Gaijin Games KFT
// SqratConst: Const Table Binding
//

//
// Copyright (c) 2009 Brandon Jones
//
// This software is provided 'as-is', without any express or implied
// warranty. In no event will the authors be held liable for any damages
// arising from the use of this software.
//
// Permission is granted to anyone to use this software for any purpose,
// including commercial applications, and to alter it and redistribute it
// freely, subject to the following restrictions:
//
//  1. The origin of this software must not be misrepresented; you must not
//  claim that you wrote the original software. If you use this software
//  in a product, an acknowledgment in the product documentation would be
//  appreciated but is not required.
//
//  2. Altered source versions must be plainly marked as such, and must not be
//  misrepresented as being the original software.
//
//  3. This notice may not be removed or altered from any source
//  distribution.
//

#pragma once
#if !defined(_SQRAT_CONST_H_)
#define _SQRAT_CONST_H_

#include <squirrel.h>
#include <string.h>

#include "sqratTable.h"

namespace Sqrat {

class ConstTable : public TableBase {
public:
    ConstTable(HSQUIRRELVM v) : TableBase(v) {
        sq_pushconsttable(vm);
        SQRAT_VERIFY(SQ_SUCCEEDED(sq_getstackobj(vm,-1, &obj)));
        sq_addref(v, &obj);
        sq_pop(v, 1);
    }

    template <typename T, SQRAT_STD::enable_if_t<SQRAT_STD::is_arithmetic_v<T> || SQRAT_STD::is_enum_v<T>, int> = 0>
    ConstTable& Const(const char* name, T val) {
        BindValue<T>(name, strlen(name), val, false);
        return *this;
    }

    ConstTable& Const(const char* name, const char* val) {
        BindValue<const char*>(name, strlen(name), val, false);
        return *this;
    }
};

}

#endif
