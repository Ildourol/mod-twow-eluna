// BSD-3-Clause
// Copyright (c) 2022, Rochet2 <rochet2@post.com>
// All rights reserved.
//
// Redistribution and use in source and binary forms, with or without
// modification, are permitted provided that the following conditions are met:
//
// * Redistributions of source code must retain the above copyright notice, this
//   list of conditions and the following disclaimer.
//
// * Redistributions in binary form must reproduce the above copyright notice,
//   this list of conditions and the following disclaimer in the documentation
//   and/or other materials provided with the distribution.
//
// * Neither the name of the copyright holder nor the names of its
//   contributors may be used to endorse or promote products derived from
//   this software without specific prior written permission.
//
// THIS SOFTWARE IS PROVIDED BY THE COPYRIGHT HOLDERS AND CONTRIBUTORS "AS IS"
// AND ANY EXPRESS OR IMPLIED WARRANTIES, INCLUDING, BUT NOT LIMITED TO, THE
// IMPLIED WARRANTIES OF MERCHANTABILITY AND FITNESS FOR A PARTICULAR PURPOSE ARE
// DISCLAIMED. IN NO EVENT SHALL THE COPYRIGHT HOLDER OR CONTRIBUTORS BE LIABLE
// FOR ANY DIRECT, INDIRECT, INCIDENTAL, SPECIAL, EXEMPLARY, OR CONSEQUENTIAL
// DAMAGES (INCLUDING, BUT NOT LIMITED TO, PROCUREMENT OF SUBSTITUTE GOODS OR
// SERVICES; LOSS OF USE, DATA, OR PROFITS; OR BUSINESS INTERRUPTION) HOWEVER
// CAUSED AND ON ANY THEORY OF LIABILITY, WHETHER IN CONTRACT, STRICT LIABILITY,
// OR TORT (INCLUDING NEGLIGENCE OR OTHERWISE) ARISING IN ANY WAY OUT OF THE USE
// OF THIS SOFTWARE, EVEN IF ADVISED OF THE POSSIBILITY OF SUCH DAMAGE.

#pragma once

#include <unordered_map> // std::unordered_map
#include <string> // std::to_string, std::string
#include <memory> // std::unique_ptr, std::shared_ptr
#include <initializer_list> // std::initializer_list
#include <utility> // std::pair, std::make_pair, std::move

constexpr const char* LUAVAL_MT_NAME = "LuaVal";
class LuaVal;
struct lua_State;

size_t LuaValHash(LuaVal const& k);

namespace std {

    template <>
    struct hash<LuaVal>
    {
        std::size_t operator()(const LuaVal& k) const
        {
            return LuaValHash(k);
        }
    };
}

class LuaVal
{
public:
    enum class Kind
    {
        Nil,
        String,
        Map,
        Bool,
        Double
    };

    typedef std::unordered_map<LuaVal, LuaVal> MapType;
    typedef std::shared_ptr<MapType> WrappedMap;

    static int lua_get(lua_State* L);
    static int lua_set(lua_State* L);

    static std::string to_string_map(MapType const* ptr);
    int asObject(lua_State* L) const;
    int asLua(lua_State* L, unsigned int depth) const;
    static LuaVal AsLuaVal(lua_State* L, int index);
    static LuaVal FromTable(lua_State* L, int index);
    static int lua_asLua(lua_State* L);
    static int lua_AsLuaVal(lua_State* L);
    static int lua_gc(lua_State* L);
    static int lua_to_string(lua_State* L);

    static LuaVal* GetLuaVal(lua_State* L, int index);
    static LuaVal* GetCheckLuaVal(lua_State* L, int index);
    static int PushLuaVal(lua_State* L, LuaVal const& lv);
    static void Register(lua_State* L);

    bool operator<(LuaVal const& b) const
    {
        if (kind != b.kind)
            return static_cast<int>(kind) < static_cast<int>(b.kind);
        switch (kind)
        {
        case Kind::Nil:    return false;
        case Kind::String: return strVal < b.strVal;
        case Kind::Map:    return mapVal < b.mapVal;
        case Kind::Bool:   return boolVal < b.boolVal;
        case Kind::Double: return doubleVal < b.doubleVal;
        }
        return false;
    }

    bool operator==(LuaVal const& b) const
    {
        if (kind != b.kind)
            return false;
        switch (kind)
        {
        case Kind::Nil:    return true;
        case Kind::String: return strVal == b.strVal;
        case Kind::Map:    return mapVal == b.mapVal;
        case Kind::Bool:   return boolVal == b.boolVal;
        case Kind::Double: return doubleVal == b.doubleVal;
        }
        return false;
    }

    std::string to_string() const
    {
        switch (kind)
        {
        case Kind::Nil:    return "nil";
        case Kind::String: return strVal;
        case Kind::Map:    return LuaVal::to_string_map(mapVal.get());
        case Kind::Bool:   return boolVal ? "true" : "false";
        case Kind::Double: return std::to_string(doubleVal);
        }
        return "nil";
    }

    LuaVal() : kind(Kind::Nil), boolVal(false), doubleVal(0.0) {}
    LuaVal(std::string const& s) : kind(Kind::String), strVal(s), boolVal(false), doubleVal(0.0) {}
    LuaVal(bool b) : kind(Kind::Bool), boolVal(b), doubleVal(0.0) {}
    LuaVal(double d) : kind(Kind::Double), boolVal(false), doubleVal(d) {}
    LuaVal(MapType const& t) : kind(Kind::Map), mapVal(std::make_shared<MapType>(t)), boolVal(false), doubleVal(0.0) {}
    LuaVal(std::initializer_list<std::pair<const LuaVal, LuaVal> /* MapType::value_type */> const& l) : kind(Kind::Map), mapVal(std::make_shared<MapType>(l)), boolVal(false), doubleVal(0.0) {}

    LuaVal(LuaVal&& b) noexcept = default;
    LuaVal(const LuaVal& b) = default;
    ~LuaVal() = default;
    LuaVal& operator=(LuaVal&& b) noexcept = default;
    LuaVal& operator=(const LuaVal& b) = default;

    LuaVal clone() const {
        if (kind == Kind::Map && mapVal)
            return LuaVal(*mapVal);
        return *this;
    }
    LuaVal reference() const {
        return *this;
    }

    Kind kind;
    std::string strVal;
    WrappedMap mapVal;
    bool boolVal;
    double doubleVal;
};
