#pragma once
#include <clang-c/Index.h>
#include <filesystem>
#include <iostream>
#include <fstream>
#include <cmath>
#include <map>
#include <unordered_map>
#include <optional>
#include <sstream>
#include <algorithm>
#define WIN32_LEAN_AND_MEAN
#define NOMINMAX
#include <windows.h>
using namespace bcm;
namespace fs = std::filesystem;
using C = CXCursor;
using Nodes = vector<C>;
using K = CXCursorKind;
string utf8(fs::path p) {
    auto u = p.u8string();
    return string(u.begin(), u.end());
}
string str(CXString x) {
    auto p = clang_getCString(x);
    string r = p ? p : "";
    clang_disposeString(x);
    return r;
}
string name(C x) {
    return str(clang_getCursorSpelling(x));
}
string binary(C x) {
    return str(clang_getBinaryOperatorKindSpelling(clang_getCursorBinaryOperatorKind(x)));
}
auto unary(C x) {
    return clang_getCursorUnaryOperatorKind(x);
}
Nodes kids(C c) {
    Nodes v;
    clang_visitChildren(
        c,
        [](C x, C, CXClientData p) {
            static_cast<Nodes *>(p)->push_back(x);
            return CXChildVisit_Continue;
        },
        &v);
    return v;
}
C strip(C c) {
    while (c.kind == CXCursor_ParenExpr || c.kind == CXCursor_UnexposedExpr) {
        auto v = kids(c);
        if (v.size() != 1)
            break;
        c = v.front();
    }
    return c;
}
CXType canonicalType(C c) {
    auto t = clang_getCanonicalType(clang_getCursorType(c));
    // In a declaration such as int apply(int fn(int), int a[]), the cursors
    // still carry the written types. The function type has the adjusted pointers.
    if (t.kind == CXType_ConstantArray || t.kind == CXType_IncompleteArray ||
        t.kind == CXType_FunctionProto || t.kind == CXType_FunctionNoProto) {
        auto arg = c.kind == CXCursor_ParmDecl ? c : clang_getCursorReferenced(c);
        if (arg.kind == CXCursor_ParmDecl) {
            auto owner = clang_getCursorSemanticParent(arg);
            auto fn = clang_getCanonicalType(clang_getCursorType(owner));
            for (int i = 0; i < clang_getNumArgTypes(fn); ++i) {
                if (clang_equalCursors(arg, clang_Cursor_getArgument(owner, i))) {
                    auto param = clang_getCanonicalType(clang_getArgType(fn, i));
                    if (param.kind == CXType_Pointer)
                        return param;
                    break;
                }
            }
        }
    }
    return t;
}
auto type(C c) {
    return canonicalType(c).kind;
}
bool real(CXTypeKind k) {
    return k == CXType_Double || k == CXType_Float;
}
[[noreturn]] void fail(C, string);
bool scalar(CXTypeKind k) {
    return k == CXType_Bool || (k >= CXType_Char_S && k <= CXType_LongLong && k != CXType_WChar) ||
           real(k) || k == CXType_UChar || k == CXType_UShort || k == CXType_UInt || k == CXType_ULong ||
           k == CXType_ULongLong;
}
bool pointer(C c) {
    return type(c) == CXType_Pointer || type(c) == CXType_ConstantArray;
}
int stride(C c) {
    CXType t = canonicalType(c);
    auto element =
        t.kind == CXType_ConstantArray ? clang_getArrayElementType(t) : clang_getPointeeType(t);
    auto size = clang_Type_getSizeOf(element);
    if (size < 1 || size > 16384)
        fail(c, "指针步长不受支持");
    return int(size);
}
string position(C c) {
    CXFile f;
    unsigned l, col;
    clang_getExpansionLocation(clang_getCursorLocation(c), &f, &l, &col, nullptr);
    return (f ? str(clang_getFileName(f)) : "input") + ":" + to_string(l) + ":" + to_string(col);
}
[[noreturn]] void fail(C c, string msg) {
    throw runtime_error(position(c) + ": " + msg + " [" + str(clang_getCursorKindSpelling(c.kind)) + " " +
                        name(c) + "]");
}
J constant(C c, bool byteString = false) {
    if (c.kind == CXCursor_StringLiteral) {
        auto s = name(c);
        if (s.size() < 2 || s.front() != '"' || s.back() != '"')
            fail(c, "只支持普通 UTF-8 字符串");
        string r;
        for (size_t i = 1; i < s.size() - 1; i++) {
            if (s[i] != '\\') {
                r += s[i];
                continue;
            }
            char a = s.at(++i);
            if (a == 'n')
                r += '\n';
            else if (a == 't')
                r += '\t';
            else if (a == 'r')
                r += '\r';
            else if (a == '"' || a == '\\' || a == '\'')
                r += a;
            else if (a == 'x' || (a >= '0' && a <= '7')) {
                bool hex = a == 'x';
                size_t first = i + hex, last = first;
                while (last < s.size() - 1 && last - first < (hex ? 2 : 3) &&
                       (hex ? isxdigit((unsigned char)s[last]) : s[last] >= '0' && s[last] <= '7'))
                    ++last;
                if (first == last)
                    fail(c, "无效字符转义");
                int value = stoi(s.substr(first, last - first), nullptr, hex ? 16 : 8);
                if ((!byteString && value == 0) || value > 255)
                    fail(c, "字符串中不支持这个字节");
                r += char(value);
                i = last - 1;
            } else
                fail(c, "字符串包含不支持的转义");
        }
        return r;
    }
    auto e = clang_Cursor_Evaluate(c);
    if (!e)
        fail(c, "需要编译期常量");
    J v;
    switch (clang_EvalResult_getKind(e)) {
    case CXEval_Int:
        if (clang_EvalResult_isUnsignedInt(e))
            v = clang_EvalResult_getAsUnsigned(e);
        else
            v = clang_EvalResult_getAsLongLong(e);
        break;
    case CXEval_Float:
        v = clang_EvalResult_getAsDouble(e);
        break;
    case CXEval_StrLiteral:
        v = string(clang_EvalResult_getAsStr(e));
        break;
    default:
        break;
    }
    clang_EvalResult_dispose(e);
    if (v.is_null())
        fail(c, "不支持此常量");
    if (v.is_number() && (!isfinite(v.get<double>()) || abs(v.get<double>()) > 9007199254740991.0))
        fail(c, "数值超出可精确表示范围");
    return v;
}
bool istest(C c) {
    c = strip(c);
    if (c.kind == CXCursor_BinaryOperator) {
        auto k = clang_getCursorBinaryOperatorKind(c);
        return (k >= CXBinaryOperator_LT && k <= CXBinaryOperator_NE) || k == CXBinaryOperator_LAnd ||
               k == CXBinaryOperator_LOr;
    }
    if (c.kind == CXCursor_CallExpr && (name(c) == "keyPressed" || name(c) == "mouseDown")) {
        auto fn = clang_getCursorReferenced(c);
        return fn.kind == CXCursor_FunctionDecl &&
               clang_Location_isInSystemHeader(clang_getCursorLocation(fn));
    }
    return c.kind == CXCursor_UnaryOperator && unary(c) == CXUnaryOperator_LNot;
}
bool hasContinue(C c) {
    if (c.kind == CXCursor_LambdaExpr)
        return false;
    if (c.kind == CXCursor_ContinueStmt)
        return true;
    if (c.kind == CXCursor_WhileStmt || c.kind == CXCursor_ForStmt || c.kind == CXCursor_DoStmt ||
        c.kind == CXCursor_CXXForRangeStmt)
        return false;
    for (auto child : kids(c))
        if (hasContinue(child))
            return true;
    return false;
}
bool hasReturn(C c) {
    if (c.kind == CXCursor_LambdaExpr)
        return false;
    if (c.kind == CXCursor_ReturnStmt)
        return true;
    for (auto a : kids(c))
        if (hasReturn(a))
            return true;
    return false;
}
unsigned offset(CXSourceLocation location) {
    unsigned pos;
    clang_getExpansionLocation(location, nullptr, nullptr, nullptr, &pos);
    return pos;
}
// Clang omits null statements from the children of partial for headers.
// Use real token locations to distinguish for(;test;step) from for(init;test;).
vector<unsigned> separators(C c) {
    vector<unsigned> result;
    auto tu = clang_Cursor_getTranslationUnit(c);
    CXToken *tokens = nullptr;
    unsigned count = 0;
    clang_tokenize(tu, clang_getCursorExtent(c), &tokens, &count);
    int depth = 0;
    for (unsigned i = 0; i < count; i++) {
        if (clang_getTokenKind(tokens[i]) != CXToken_Punctuation)
            continue;
        auto s = str(clang_getTokenSpelling(tu, tokens[i]));
        if (s == "(" || s == "[" || s == "{")
            ++depth;
        else if (s == ")" || s == "]" || s == "}") {
            if (--depth == 0)
                break;
        } else if (s == ";" && depth == 1)
            result.push_back(offset(clang_getTokenLocation(tu, tokens[i])));
    }
    clang_disposeTokens(tu, tokens, count);
    return result;
}
#include "vfs.hpp"
#include "memory.hpp"
#include "integer.hpp"
struct Compiler {
    // Template instances can share source locations and spellings. Hashes
    // alone are not identities; intern canonical cursors for this TU only.
    struct Hash {
        size_t operator()(C c) const { return clang_hashCursor(c); }
    };
    struct Equal {
        bool operator()(C a, C b) const { return clang_equalCursors(a, b) != 0; }
    };
    unordered_map<C, unsigned, Hash, Equal> ids;
    unsigned key(C c) {
        if (clang_Cursor_isNull(c))
            return 0;
        return ids.try_emplace(clang_getCanonicalCursor(c), unsigned(ids.size() + 1)).first->second;
    }
    unsigned ref(C c) { return key(clang_getCursorReferenced(c)); }
    VirtualDisk disk;
    Project p;
    Memory mem{p};
    Integers integers{p};
    map<unsigned, string> vars, params;
    map<unsigned, int> sizes;
    map<unsigned, Func> funcs;
    map<unsigned, set<unsigned>> deps;
    set<unsigned> recursive, mutableParams;
    static constexpr int levels = 64;
    string depth;
    vector<string> locals;
    unsigned current = 0, entry = 0;
    string output, skip;
    unsigned switchDepth = 0;
    bool nestedMain = false;
    Code startup;
    bool monitor = false;
    int tempCount = 0;
    string local(string label, bool visible = false) {
        auto k = p.var(label, 0, visible);
        if (!depth.empty())
            locals.push_back(k);
        return k;
    }
    string tmp() { return local("t_" + to_string(++tempCount)); }
    J capture(Code &out, J x) {
        if (!x.is_object())
            return x;
        string t = tmp();
        out.push_back(setv(t, x));
        return getv(t);
    }
    J math1(string opName, J value, bool round = false) {
        return block(round ? "math_round" : "math_single", {{"OP", opName}}, {{"NUM", value}});
    }
    J trunc0(J x, Code &out) {
        if (x.is_number())
            return trunc(x.get<double>());
        auto value = capture(out, x);
        string t = tmp();
        out.push_back(choose(cmp("LT", value, 0), {setv(t, math1("ROUNDUP", value, true))},
                             {setv(t, math1("ROUNDDOWN", value, true))}));
        return getv(t);
    }
#include "checks.inc"
    J arith(C c, string o, J a, J b, Code &out, bool floating) {
        auto kind = type(c);
        if (c.kind == CXCursor_CompoundAssignOperator && !pointer(c)) {
            auto operands = kids(c);
            auto rhs = type(operands.at(1));
            if (Integers::bits(kind) < 32 && Integers::bits(kind) > 0)
                kind = CXType_Int;
            if (o != "<<" && o != ">>" && !floating) {
                if (Integers::bits(rhs) > Integers::bits(kind) ||
                    (Integers::bits(rhs) == Integers::bits(kind) && Integers::uns(rhs)))
                    kind = rhs;
                a = Integers::narrow(a, type(operands[0]), kind);
                b = Integers::narrow(b, rhs, kind);
            }
        }
        if (o == "&" || o == "|" || o == "^")
            return integers.bitwise(c, o, a, b, kind);
        if (o == "<<" || o == ">>")
            return checkedShift(c, out, o, a, b, kind);
        bool u32 = Integers::uns(kind) && Integers::bits(kind) == 32 && !floating;
        if (u32 && (o == "+" || o == "-"))
            return Integers::wrap(op(o == "+" ? "ADD" : "MINUS", a, b), kind);
        if (u32 && o == "*")
            return integers.product(a, b);
        if (o == "+" || o == "-" || o == "*") {
            J result = op(o == "+" ? "ADD" : o == "-" ? "MINUS" : "MULTIPLY", a, b);
            return floating ? result : signedResult(c, out, result, kind);
        }
        if (o == "/" || o == "%") {
            if (b.is_number() && b.get<double>() == 0)
                fail(c, "除数为零");
            if (o == "%" || (checkUB && !floating)) {
                a = capture(out, a);
                b = capture(out, b);
            }
            if (checkUB && !floating) {
                if (!b.is_number())
                    trap(c, out, cmp("EQ", b, 0), "整数除零或取模零");
                if (signed32(kind))
                    trap(c, out, VirtualDisk::both(cmp("EQ", a, -2147483648LL), cmp("EQ", b, -1)),
                         "有符号除法溢出");
            }
            J q = op("DIVIDE", a, b);
            if (o == "/")
                return floating ? q : trunc0(q, out);
            return op("MINUS", a, op("MULTIPLY", trunc0(q, out), b));
        }
        fail(c, "不支持的运算符 " + o);
    }
    J numberBool(J x, Code &out) {
        auto t = tmp();
        out.push_back(choose(x, {setv(t, 1)}, {setv(t, 0)}));
        return getv(t);
    }
    J condition(C src, Code &out) {
        C c = strip(src);
        Nodes v = kids(c);
        if (c.kind == CXCursor_UnaryOperator && unary(c) == CXUnaryOperator_LNot)
            return neg(condition(v.at(0), out));
        if (c.kind == CXCursor_BinaryOperator) {
            auto o = binary(c);
            if (o == "&&" || o == "||") {
                auto a = condition(v.at(0), out);
                Code rhs;
                auto b = condition(v.at(1), rhs);
                string t = tmp();
                bool both = o == "&&";
                rhs.push_back(choose(b, {setv(t, 1)}, {setv(t, 0)}));
                out.push_back(choose(both ? a : neg(a), rhs, {setv(t, both ? 0 : 1)}));
                return cmp("NEQ", getv(t), 0);
            }
            static const map<string, string> ops = {{"<", "LT"},   {">", "GT"},   {"==", "EQ"},
                                                    {"!=", "NEQ"}, {"<=", "LTE"}, {">=", "GTE"}};
            if (ops.contains(o)) {
                J a = expr(v.at(0), out), b = expr(v.at(1), out);
                return cmp(ops.at(o), a, b);
            }
        }
        if (c.kind == CXCursor_CallExpr && istest(c)) {
            if (name(c) == "mouseDown")
                return block("mouse_down", {{"mouse_event_type", "down"}});
            J n = constant(clang_Cursor_getArgument(c, 0));
            if (!n.is_number_integer() || n < 0 || n > 255)
                fail(c, "按键码应为常量 0～255");
            return block("check_key", {{"key_event_type", "down"}, {"key", n.dump()}});
        }
        return cmp("NEQ", expr(c, out), 0);
    }
    struct Target {
        string var;
        J index;
        Memory *memory = nullptr;
        int width = 0;
        J read() const {
            if (memory)
                return memory->load(index, width);
            return index.is_null() ? getv(var) : item(var, index);
        }
        J write(J x) const {
            if (memory)
                return memory->store(index, width, x);
            return index.is_null() ? setv(var, x) : item(var, index, x);
        }
    };
#include "callbacks.inc"
#include "lambdas.inc"
#include "objects.inc"
#include "lifetime.inc"
    void scanAddresses(C c) {
        if (c.kind == CXCursor_LambdaExpr || c.kind == CXCursor_StaticAssert)
            return; // Its body is analyzed separately under operator()'s ID.
        inspectCallback(c);
        scanReferences(c);
        if (c.kind == CXCursor_VarDecl && type(c) == CXType_Record && !lambdaType(c)) {
            auto dt = destructorOf(canonicalType(c));
            if (!clang_Cursor_isNull(dt))
                deps[current].insert(key(dt));
        }
        auto v = kids(c);
        if (c.kind == CXCursor_CallExpr && name(c) == "scanf" && !indirect(c))
            return;
        if (c.kind == CXCursor_VarDecl && type(c) == CXType_ConstantArray &&
            clang_getArrayElementType(canonicalType(c)).kind == CXType_Char_S)
            mem.arrays = true;
        if (c.kind == CXCursor_CallExpr)
            deps[current].insert(ref(c));
        if ((c.kind == CXCursor_BinaryOperator && binary(c) == "=") ||
            c.kind == CXCursor_CompoundAssignOperator ||
            (c.kind == CXCursor_UnaryOperator && unary(c) >= CXUnaryOperator_PostInc &&
             unary(c) <= CXUnaryOperator_PreDec)) {
            C a = strip(v.at(0));
            if (a.kind == CXCursor_DeclRefExpr && clang_getCursorReferenced(a).kind == CXCursor_ParmDecl)
                mutableParams.insert(ref(a));
        }
        if (c.kind == CXCursor_UnaryOperator && unary(c) == CXUnaryOperator_AddrOf) {
            C a = strip(v.at(0));
            if (a.kind == CXCursor_DeclRefExpr)
                mem.taken.insert(ref(a));
            else
                mem.arrays = true;
        }
        if ((c.kind == CXCursor_VarDecl || c.kind == CXCursor_ParmDecl) &&
            ((type(c) == CXType_Pointer && !VirtualDisk::isFile(canonicalType(c))) ||
             type(c) == CXType_Record ||
             (type(c) == CXType_ConstantArray &&
              (clang_getArrayElementType(canonicalType(c)).kind == CXType_ConstantArray ||
               clang_getArrayElementType(canonicalType(c)).kind == CXType_Pointer ||
               clang_getArrayElementType(canonicalType(c)).kind == CXType_Record))))
            mem.arrays = true;
        if (c.kind == CXCursor_CallExpr &&
            (Memory::builtin(name(c)) || name(c) == "fread" || name(c) == "fwrite"))
            mem.arrays = true;
        if (c.kind == CXCursor_MemberRefExpr)
            mem.arrays = true;
        // A direct call does not make the named function a callback candidate.
        // Inspect every other occurrence, including expressions producing a callee.
        for (size_t i = 0; i < v.size(); ++i) {
            if (i == 0 && c.kind == CXCursor_CallExpr && !indirect(c) &&
                strip(v[i]).kind == CXCursor_DeclRefExpr && ref(strip(v[i])) == ref(c))
                continue;
            scanAddresses(v[i]);
        }
    }
    J address(C src, Code &out, bool access = false) {
        auto c = strip(src);
        auto v = kids(c);
        if (c.kind == CXCursor_DeclRefExpr && captured.contains(ref(c)))
            return captured.at(ref(c));
        if (c.kind == CXCursor_CallExpr && type(c) == CXType_Record)
            return recordSource(c, out);
        if (c.kind == CXCursor_DeclRefExpr && functionType(canonicalType(c)))
            return functionToken(c);
        if (refCall(c) && (indirect(c) || funcs.contains(ref(c))))
            return invoke(c, out, true);
        if (c.kind == CXCursor_ConditionalOperator) {
            auto dest = tmp();
            auto cond = condition(v.at(0), out);
            Code yes, no;
            auto a = address(v.at(1), yes), b = address(v.at(2), no);
            yes.push_back(setv(dest, a));
            no.push_back(setv(dest, b));
            out.push_back(choose(cond, yes, no));
            return getv(dest);
        }
        if (c.kind == CXCursor_DeclRefExpr && mem.addresses.contains(ref(c)))
            return mem.addresses.at(ref(c));
        if (c.kind == CXCursor_UnaryOperator && unary(c) == CXUnaryOperator_Deref)
            return expr(v.at(0), out);
        if (c.kind == CXCursor_ArraySubscriptExpr) {
            if (!pointer(v.at(0)))
                swap(v.at(0), v.at(1));
            auto base = expr(v.at(0), out), i = expr(v.at(1), out);
            auto array = canonicalType(strip(v[0]));
            if (access && checkUB && array.kind == CXType_ConstantArray)
                i = checkedIndex(c, i, int(clang_getArraySize(array)), out);
            return op("ADD", base, op("MULTIPLY", i, stride(v.at(0))));
        }
        if (c.kind == CXCursor_MemberRefExpr) {
            auto decl = clang_getCursorReferenced(c);
            auto off = clang_Cursor_getOffsetOfField(decl);
            if (off < 0 || off % 8 || clang_Cursor_isBitField(decl))
                fail(c, "不支持位域");
            auto base = v.empty()            ? self(c)
                        : pointer(v.front()) ? expr(v.front(), out)
                                             : address(v.front(), out);
            return op("ADD", base, off / 8);
        }
        fail(c, "此表达式没有虚拟地址");
    }
    J pointerExpr(C c, Code &out) {
        auto x = strip(c);
        if (x.kind == CXCursor_StringLiteral)
            return mem.literal(x, constant(x, true).get<string>());
        return expr(c, out);
    }
    J asText(C c, Code &out) {
        if (strip(c).kind == CXCursor_StringLiteral)
            return constant(strip(c));
        if (!pointer(c))
            fail(c, "需要字符指针");
        return mem.routine("display").call({pointerExpr(c, out)}, true);
    }
    Target target(C src, Code &out, bool reuse = false) {
        C c = strip(src);
        if (refCall(c) || (c.kind == CXCursor_DeclRefExpr && mem.addresses.contains(ref(c))) ||
            (c.kind == CXCursor_UnaryOperator && unary(c) == CXUnaryOperator_Deref) ||
            c.kind == CXCursor_MemberRefExpr ||
            (c.kind == CXCursor_ArraySubscriptExpr && !sizes.contains(ref(strip(kids(c).at(0)))))) {
            J ptr = address(c, out, true);
            auto w = Memory::width(c, canonicalType(c));
            ptr = checkedAddress(c, ptr, w, out);
            return {"", reuse && !checkUB ? capture(out, ptr) : ptr, &mem, w};
        }
        if (c.kind == CXCursor_DeclRefExpr && vars.contains(ref(c)) && !sizes.contains(ref(c)))
            return {vars.at(ref(c)), nullptr};
        if (c.kind == CXCursor_ArraySubscriptExpr) {
            auto v = kids(c);
            auto r = ref(strip(v.at(0)));
            if (!sizes.contains(r))
                fail(c, "仅支持定长一维数组");
            J ix = checkedIndex(c, expr(v.at(1), out), sizes.at(r), out);
            if (reuse && !checkUB)
                ix = capture(out, ix);
            return {vars.at(r), op("ADD", ix, 1)};
        }
        fail(c, "此位置需要可写变量或数组元素");
    }
    Nodes args(C c) {
        Nodes v;
        for (int i = 0; i < clang_Cursor_getNumArguments(c); ++i)
            v.push_back(clang_Cursor_getArgument(c, i));
        return v;
    }
    J transfer(C c, const Nodes &a, Code &out) {
        bool reading = name(c) == "fread";
        if (a.size() != 4)
            fail(c, "块读写需要四个参数");
        disk.start(p);
        mem.enable();
        if (reading)
            disk.ensureRead(p);
        else
            disk.ensureWrite(p);
        J ptr = capture(out, pointerExpr(a[0], out));
        J width = capture(out, expr(a[1], out)), count = capture(out, expr(a[2], out)),
          handle = capture(out, expr(a[3], out));
        auto index = tmp(), last = tmp(), result = tmp();
        J addr = op("ADD", ptr, getv(index));
        J value = reading ? disk.reader.call({handle}, true)
                          : disk.writer.call({handle, item(mem.ram, addr)}, true);
        Code step = {setv(last, value), choose(cmp("EQ", getv(last), -1), {block("break")})};
        if (reading)
            step.push_back(item(mem.ram, addr, getv(last)));
        step.push_back(setv(index, op("ADD", getv(index), 1)));
        Code transfer = {
            setv(index, 0),
            VirtualDisk::loopUntil(cmp("GTE", getv(index), op("MULTIPLY", width, count)), step),
            setv(result, math1("ROUNDDOWN", op("DIVIDE", getv(index), width), true))};
        auto ok = VirtualDisk::both(cmp("GT", width, 0), cmp("GT", count, 0));
        auto bounds = VirtualDisk::both(cmp("GTE", handle, 1), cmp("LTE", handle, VirtualDisk::maxOpen));
        out.push_back(setv(result, 0));
        out.push_back(choose(VirtualDisk::both(bounds, ok),
                             {choose(cmp("GT", item(disk.file, handle), 0), transfer)}));
        return getv(result);
    }
    static bool mathBuiltin(const string &n) {
        return n == "pow" || n == "sqrt" || n == "fabs" || n == "abs" || n == "floor" || n == "ceil";
    }
    J mathCall(const string &n, const Code &args) {
        if (n == "pow")
            return op("POWER", args.at(0), args.at(1));
        if (n == "sqrt")
            return math1("ROOT", args.at(0));
        if (n == "fabs" || n == "abs")
            return math1("ABS", args.at(0));
        return math1(n == "floor" ? "ROUNDDOWN" : "ROUNDUP", args.at(0), true);
    }
    J call(C c, Code &out, bool asExpr) {
        if (clang_getCursorReferenced(c).kind == CXCursor_ConversionFunction)
            return lambdaToken(c, clang_getCursorReferenced(c), out);
        if (indirect(c) || funcs.contains(ref(c))) {
            auto value = invoke(c, out, asExpr);
            if (asExpr && refCall(c) && type(c) != CXType_Record && type(c) != CXType_ConstantArray &&
                !functionType(canonicalType(c))) {
                auto width = Memory::width(c, canonicalType(c));
                return mem.load(checkedAddress(c, value, width, out), width);
            }
            return value;
        }
        auto n = name(c);
        auto list = args(c);
        Code v;
        if (!funcs.contains(ref(c)) && (n == "fread" || n == "fwrite"))
            return transfer(c, list, out);
        if (!funcs.contains(ref(c)) && VirtualDisk::accepts(n))
            return disk.emit(p, c, list, out, [&](C arg) { return expr(arg, out); });
        if (!funcs.contains(ref(c)) && Memory::builtin(n)) {
            for (auto a : list)
                v.push_back(pointerExpr(a, out));
            if (n == "free" || n == "realloc")
                v.at(0) = checkedAddress(c, v.at(0), 0, out, true);
            if (n == "free" && asExpr)
                fail(c, "free 没有返回值");
            return mem.routine(n).call(v, asExpr);
        }
        if (!asExpr && n == "say" && !funcs.contains(ref(c)) && list.size() == 1)
            return say(asText(list[0], out));
        for (auto a : list)
            v.push_back(expr(a, out));
        if (checkUB && n == "abs" && v.size() == 1) {
            v[0] = capture(out, v[0]);
            trap(c, out, cmp("EQ", v[0], -2147483648LL), "abs 结果溢出");
        }
        if (asExpr) {
            if (n == "mouseX" || n == "mouseY")
                return block("get_mouse_info", {{"position", n == "mouseX" ? "x" : "y"}});
            if (n == "randomInt" && v.size() == 2)
                return block("random", {}, {{"a", v[0]}, {"b", v[1]}});
            if (mathBuiltin(n) && v.size() == (n == "pow" ? 2 : 1))
                return mathCall(n, v);
        } else {
            if ((n == "kitten_say" || n == "say") && v.size() == 1)
                return say(v[0]);
            if (n == "setXY" && v.size() == 2)
                return block("self_move_to", {}, {{"x", v[0]}, {"y", v[1]}});
            if (v.size() == 1 && (n == "changeX" || n == "changeY" || n == "setX" || n == "setY")) {
                J f = {{"coordinary", n.back() == 'X' ? "x" : "y"}};
                bool change = n.starts_with("change");
                if (change)
                    f["increase"] = "increase";
                return block(change ? "self_change_coordinate" : "self_set_position", f,
                             {{"value", v[0]}});
            }
            static const map<string, pair<string, string>> builtins = {
                {"waitSeconds", {"wait", "time"}},
                {"move", {"self_go_forward", "steps"}},
                {"turn", {"self_rotate", "degrees"}},
                {"setSize", {"set_scale", "scale"}},
                {"penSize", {"self_set_pen_size", "size"}},
                {"show", {"self_appear", ""}},
                {"hide", {"self_disappear", ""}},
                {"penDown", {"self_pen_down", ""}},
                {"penUp", {"self_pen_up", ""}},
                {"clearPen", {"clear_drawing", ""}}};
            if (builtins.contains(n)) {
                auto [t, slot] = builtins.at(n);
                if (v.empty() && slot.empty())
                    return block(t);
                if (v.size() == 1 && !slot.empty())
                    return block(t, {}, {{slot, v[0]}});
            }
        }
        fail(c, "无对应的编程猫函数或外部库实现");
    }
    J expr(C c, Code &out) {
        Nodes v = kids(c);
        switch (c.kind) {
        case CXCursor_ParenExpr:
        case CXCursor_UnexposedExpr:
        case CXCursor_CStyleCastExpr:
        case CXCursor_CXXStaticCastExpr:
        case CXCursor_CXXFunctionalCastExpr: {
            erase_if(v, [](C x) {
                return x.kind == CXCursor_TypeRef || x.kind == CXCursor_ParmDecl ||
                       x.kind == CXCursor_NamespaceRef;
            });
            if (v.size() != 1)
                fail(c, "不能处理此类型转换");
            C a = v.front();
            bool dstFn = functionType(signature(canonicalType(c)));
            bool srcFn = functionType(signature(canonicalType(a)));
            if (dstFn && srcFn && !compatible(canonicalType(c), canonicalType(a)))
                fail(c, "不支持不兼容函数指针转换");
            if (type(c) == CXType_Bool && type(a) != CXType_Bool && !istest(a))
                return numberBool(condition(a, out), out);
            J x = type(c) == CXType_Pointer && strip(a).kind == CXCursor_StringLiteral
                      ? pointerExpr(a, out)
                      : expr(a, out);
            if (srcFn && !dstFn && type(c) != CXType_Bool)
                fail(c, "不支持将函数地址转换为整数或对象指针");
            if (dstFn && !srcFn && x != 0)
                fail(c, "不能将非空对象指针或整数转换为函数指针");
            if (real(type(a)) && scalar(type(c)) && !real(type(c)))
                x = trunc0(x, out);
            if (type(c) == CXType_Pointer && type(a) != CXType_Pointer &&
                type(a) != CXType_ConstantArray && !functionType(canonicalType(a)) &&
                type(a) != CXType_NullPtr && x != 0)
                fail(c, "仅允许兼容的对象指针或空指针转换");
            if (c.kind != CXCursor_UnexposedExpr && c.kind != CXCursor_ParenExpr && !scalar(type(c)) &&
                !pointer(c))
                fail(c, "不支持指针转换");
            return Integers::narrow(x, type(a), type(c));
        }
        case CXCursor_CXXThisExpr:
            return self(c);
        case CXCursor_CXXNullPtrLiteralExpr:
            return 0;
        case CXCursor_IntegerLiteral:
        case CXCursor_FloatingLiteral:
        case CXCursor_CXXBoolLiteralExpr:
        case CXCursor_CharacterLiteral:
        case CXCursor_UnaryExpr:
            return constant(c);
        case CXCursor_StringLiteral: {
            auto x = constant(c);
            if (!x.is_string())
                fail(c, "只支持普通 UTF-8 文本");
            return x;
        }
        case CXCursor_DeclRefExpr: {
            auto r = ref(c);
            // A substituted integral non-type template parameter is a
            // declaration-less DeclRefExpr containing the evaluated literal.
            if (!r && name(c).empty() && scalar(type(c)))
                return constant(c);
            if (functionType(canonicalType(c)))
                return functionToken(c);
            if (type(c) == CXType_ConstantArray && mem.addresses.contains(r))
                return address(c, out);
            if (captured.contains(r))
                return target(c, out).read();
            if (params.contains(r))
                return block("procedures_2_parameter", {{"param_name", params.at(r)}});
            if (clang_getCursorReferenced(c).kind == CXCursor_EnumConstantDecl)
                return constant(c);
            return target(c, out).read();
        }
        case CXCursor_MemberRefExpr:
        case CXCursor_ArraySubscriptExpr:
            if (type(c) == CXType_ConstantArray)
                return address(c, out);
            return target(c, out).read();
        case CXCursor_ConditionalOperator: {
            string t = tmp();
            auto cond = condition(v.at(0), out);
            Code a, b;
            J x = pointer(c) ? pointerExpr(v.at(1), a) : expr(v.at(1), a);
            J y = pointer(c) ? pointerExpr(v.at(2), b) : expr(v.at(2), b);
            a.push_back(setv(t, x));
            b.push_back(setv(t, y));
            out.push_back(choose(cond, a, b));
            return getv(t);
        }
        case CXCursor_CallExpr:
            if (istest(c))
                return numberBool(condition(c, out), out);
            return call(c, out, true);
        case CXCursor_UnaryOperator: {
            if (istest(c))
                return numberBool(condition(c, out), out);
            auto u = unary(c);
            if (u == CXUnaryOperator_AddrOf)
                return address(v.at(0), out);
            if (u == CXUnaryOperator_Deref) {
                if (functionType(canonicalType(c)))
                    return expr(v.at(0), out);
                if (type(c) == CXType_ConstantArray)
                    return address(c, out);
                return target(c, out).read();
            }
            if (u == CXUnaryOperator_Plus)
                return expr(v.at(0), out);
            if (u == CXUnaryOperator_Not) {
                if (Integers::bits(type(c)) > 32)
                    fail(c, "按位取反只支持至多 32 位");
                return Integers::wrap(op("MINUS", -1, expr(v.at(0), out)), type(c));
            }
            if (u == CXUnaryOperator_Minus) {
                auto a = expr(v.at(0), out);
                if (a.is_number())
                    return Integers::assigned(-a.get<double>(), type(c));
                return Integers::assigned(signedResult(c, out, op("MINUS", 0, a), type(c)), type(c));
            }
            if (u >= CXUnaryOperator_PostInc && u <= CXUnaryOperator_PreDec) {
                auto t = target(v.at(0), out, true);
                bool post = u == CXUnaryOperator_PostInc || u == CXUnaryOperator_PostDec;
                J val = post ? capture(out, t.read()) : nullptr;
                auto result =
                    op(u == CXUnaryOperator_PreInc || u == CXUnaryOperator_PostInc ? "ADD" : "MINUS",
                       t.read(), pointer(v.at(0)) ? stride(v.at(0)) : 1);
                out.push_back(
                    t.write(Integers::assigned(signedResult(c, out, result, type(v[0])), type(v[0]))));
                return post ? val : t.read();
            }
            fail(c, "不支持此一元运算");
        }
        case CXCursor_BinaryOperator:
        case CXCursor_CompoundAssignOperator: {
            if (istest(c))
                return numberBool(condition(c, out), out);
            auto o = binary(c);
            if (o == "=" || c.kind == CXCursor_CompoundAssignOperator) {
                if (o == "=" && type(v[0]) == CXType_Record)
                    return assignRecord(c, out);
                J x = pointer(v[0]) && o == "=" ? pointerExpr(v.at(1), out) : expr(v.at(1), out);
                // Reporters execute only when consumed. C++17 evaluates the
                // RHS before the LHS, even when the latter calls a function.
                if (strip(v[0]).kind != CXCursor_DeclRefExpr)
                    x = capture(out, x);
                auto t = target(v.at(0), out, true);
                if (o != "=") {
                    if (pointer(v[0]))
                        x = op("MULTIPLY", x, stride(v[0]));
                    bool fp = real(type(v.at(0))) || real(type(v.at(1)));
                    x = arith(c, o.substr(0, o.size() - 1), t.read(), x, out, fp);
                    if (fp && !real(type(v.at(0))))
                        x = trunc0(x, out);
                    x = Integers::assigned(x, type(v[0]));
                }
                out.push_back(t.write(x));
                return t.read();
            }
            if (o == ",") {
                statement(v.at(0), out);
                return expr(v.at(1), out);
            }
            if ((o == "+" || o == "-") && (pointer(v[0]) || pointer(v[1]))) {
                if (!pointer(v[0]))
                    swap(v[0], v[1]);
                auto a = pointerExpr(v[0], out), b = expr(v[1], out);
                if (pointer(v[1]))
                    return op("DIVIDE", op("MINUS", a, b), stride(v[0]));
                return op(o == "+" ? "ADD" : "MINUS", a, op("MULTIPLY", b, stride(v[0])));
            }
            auto a = expr(v.at(0), out);
            if (o == "<<" || o == ">>")
                a = capture(out, a);
            auto b = expr(v.at(1), out);
            if (a.is_string() || b.is_string() || !scalar(type(c)))
                fail(c, "不支持指针或字符串算术");
            return arith(c, o, a, b, out, real(type(c)));
        }
        default:
            fail(c, "尚未实现这种表达式");
        }
    }

    J allocateLocal(C c, int bytes) {
        int pitch = (bytes + 15) & ~15;
        int base = mem.reserve(c, depth.empty() ? bytes : levels * pitch);
        if (depth.empty())
            return base;
        return op("ADD", base, op("MULTIPLY", op("MINUS", getv(depth), 1), pitch));
    }
    void initObject(C origin, CXType t, J base, C init, Code &out) {
        t = clang_getCanonicalType(t);
        bool has = !clang_Cursor_isNull(init);
        if (has && strip(init).kind == CXCursor_InitListExpr)
            init = strip(init);
        auto elems = has ? kids(init) : Nodes{};
        if (t.kind == CXType_ConstantArray) {
            int count = int(clang_getArraySize(t));
            auto elem = clang_getArrayElementType(t);
            if (!clang_isPODType(elem))
                fail(origin, "暂不支持非平凡对象数组");
            int bytes = int(clang_Type_getSizeOf(elem));
            if (has && strip(init).kind == CXCursor_StringLiteral && bytes == 1) {
                auto text = constant(strip(init), true).get<string>();
                for (size_t i = 0; i < text.size(); ++i)
                    out.push_back(item(mem.ram, op("ADD", base, int(i)), int((unsigned char)text[i])));
                return;
            }
            if (!has)
                return;
            if (init.kind != CXCursor_InitListExpr || int(elems.size()) > count)
                fail(init, "请使用逐层嵌套的数组初始化列表");
            for (int i = 0; i < int(elems.size()); i++)
                initObject(origin, elem, op("ADD", base, i * bytes), elems[i], out);
        } else if (t.kind == CXType_Record) {
            if (!clang_isPODType(t))
                flatLayout(origin, t);
            if (construct(origin, t, base, init, out))
                return;
            C def = clang_getTypeDeclaration(t);
            auto members = recordFields(t);
            if (has && strip(init).kind == CXCursor_CallExpr &&
                clang_getCursorReferenced(strip(init)).kind == CXCursor_Constructor &&
                clang_CXXMethod_isDefaulted(clang_getCursorReferenced(strip(init))) &&
                args(strip(init)).empty())
                has = false;
            if (has && init.kind != CXCursor_InitListExpr) {
                auto source = recordSource(init, out);
                recordCopy(origin, t, base, source, out);
                return;
            }
            // Accept std::array<int,3> a{1,2,3} as well as a{{1,2,3}}.
            // libclang presents the syntactic (not brace-expanded) list.
            if (has && !elems.empty() &&
                (elems.size() > 1 || strip(elems.front()).kind != CXCursor_InitListExpr)) {
                if (auto storage = arrayStorage(t)) {
                    initObject(origin, *storage, base, init, out);
                    return;
                }
            }
            size_t i = 0;
            for (auto m : members) {
                if (m.kind != CXCursor_FieldDecl)
                    continue;
                if (clang_Cursor_isBitField(m))
                    fail(m, "不支持位域");
                if (has && i < elems.size()) {
                    initObject(origin, canonicalType(m),
                               op("ADD", base, int(clang_Cursor_getOffsetOfField(m) / 8)), elems[i++],
                               out);
                } else if (!clang_isPODType(t)) {
                    auto value = memberDefault(m);
                    if (!clang_Cursor_isNull(value)) {
                        auto previous = initializerObject;
                        initializerObject = base;
                        initObject(m, canonicalType(m), op("ADD", base, clang_Cursor_getOffsetOfField(m) / 8),
                                   value, out);
                        initializerObject = previous;
                    }
                }
            }
            if (has && i != elems.size())
                fail(init, "记录初始化参数不匹配");
        } else {
            int w = Memory::width(origin, t);
            if (has && init.kind == CXCursor_InitListExpr) {
                if (elems.size() > 1)
                    fail(init, "标量初始化参数过多");
                has = !elems.empty();
                if (has)
                    init = elems[0];
            }
            // libclang exposes the syntactic form of aggregate initializers,
            // sometimes omitting the lambda-to-function-pointer conversion.
            J value = 0;
            if (has && t.kind == CXType_Pointer && functionType(signature(t)) &&
                lambdaType(strip(init))) {
                auto method = lambdaType(strip(init));
                if (!compatible(t, canonicalType(lambdas.at(method).method)))
                    fail(init, "lambda 签名与函数指针不匹配");
                value = lambdaPointer(init, method, out);
            } else if (has)
                value = t.kind == CXType_Pointer ? pointerExpr(init, out) : expr(init, out);
            out.push_back(mem.store(base, w, value));
        }
    }
    void declare(C c, Code &out) {
        if (current != 0 && clang_Cursor_getStorageClass(c) == CX_SC_Static) {
            auto saved = depth;
            depth.clear();
            string once = p.var("init_" + name(c));
            startup.push_back(setv(once, 0));
            Code init;
            declareObject(c, init);
            init.push_back(setv(once, 1));
            out.push_back(choose(cmp("EQ", getv(once), 0), init));
            depth = saved;
        } else
            declareObject(c, out);
    }
    void declareObject(C c, Code &out) {
        auto t = clang_getCanonicalType(clang_getCursorType(c));
        C init = clang_Cursor_getVarDeclInitializer(c);
        if (auto method = lambdaType(c)) {
            if (clang_Cursor_isNull(init) || mem.taken.contains(key(c)))
                fail(c, "不支持未初始化闭包或获取闭包对象地址");
            closures[key(c)] = closureAddresses(init, method, out, t.kind != CXType_LValueReference);
            return;
        }
        if (t.kind == CXType_LValueReference) {
            if (clang_Cursor_isNull(init))
                fail(c, "引用需要初始化");
            mem.addresses[key(c)] = capture(out, bindRef(init, t, out));
            return;
        }
        if (mem.taken.contains(key(c)) || t.kind == CXType_Record ||
            (t.kind == CXType_ConstantArray &&
             (!depth.empty() || mem.arrays ||
              (!clang_Cursor_isNull(init) && init.kind == CXCursor_StringLiteral)))) {
            auto bytes = clang_Type_getSizeOf(t);
            if (bytes < 1 || bytes > 16384)
                fail(c, "对象大小超出虚拟静态区");
            J base = allocateLocal(c, int(bytes));
            mem.addresses[key(c)] = base;
            if (t.kind == CXType_Record || t.kind == CXType_ConstantArray)
                out.push_back(mem.routine("memset").call({base, 0, bytes}, false));
            initObject(c, t, base, init, out);
            scheduleDestructor(c, t, base);
            return;
        }
        if (t.kind == CXType_ConstantArray) {
            auto count = clang_getArraySize(t);
            if (count <= 0 || count > 2048 || !scalar(clang_getArrayElementType(t).kind))
                fail(c, "数组需要 1～2048 个数值元素");
            string k = p.var(name(c), int(count));
            vars[key(c)] = k;
            sizes[key(c)] = int(count);
            Nodes elems;
            if (!clang_Cursor_isNull(init)) {
                if (init.kind != CXCursor_InitListExpr)
                    fail(init, "请用初始化列表声明数组");
                elems = kids(init);
            }
            for (int i = 0; i < count; i++) {
                J x = i < int(elems.size()) ? expr(elems[i], out) : J(0);
                out.push_back(item(k, i + 1, x));
            }
        } else {
            if (!scalar(t.kind) && t.kind != CXType_Pointer)
                fail(c, "不支持变量类型 " + str(clang_getTypeSpelling(t)));
            string k = local(name(c), monitor && p.vis < 8);
            vars[key(c)] = k;
            J value = clang_Cursor_isNull(init)  ? J(0)
                      : t.kind == CXType_Pointer ? pointerExpr(init, out)
                                                 : expr(init, out);
            out.push_back(setv(k, value));
        }
    }
    void print(J x, Code &out) {
        if (output.empty())
            output = p.var("输出", 0, true);
        // A reporter may itself print: finish it before reading the old buffer.
        if (x.is_object() && x.at("op") == "procedures_2_callreturn")
            x = capture(out, x);
        out.push_back(setv(output, join(getv(output), x)));
    }
    void input(C a, Code &out) {
        auto t = target(a, out);
        out.push_back(block("self_ask", {}, {{"text", string("输入 ") + name(strip(a))}}));
        J val = op("MULTIPLY", block("get_answer"), 1);
        if (!real(type(a)))
            val = trunc0(val, out);
        out.push_back(t.write(Integers::assigned(val, type(a))));
    }
    void stream(C c, Code &out) {
        string n = name(c);
        bool read = n == "operator>>";
        Nodes v = args(c);
        if (v.size() != 2)
            fail(c, "无法解析输入输出链");
        auto left = strip(v.front());
        if (left.kind == CXCursor_CallExpr && name(left) == n)
            stream(left, out);
        else if (name(left) != (read ? "cin" : "cout"))
            fail(c, "仅支持标准输入输出");
        auto a = v.back();
        if (read)
            input(a, out);
        else if (name(strip(a)) == "endl")
            print("\n", out);
        else if (standardString(canonicalType(a))) {
            auto [buf, length] = stringSpan(a, out);
            auto pos = tmp();
            out.push_back(setv(pos, buf));
            Code loop;
            print(mem.charAt(item(mem.ram, getv(pos))), loop);
            loop.push_back(setv(pos, op("ADD", getv(pos), 1)));
            out.push_back(block("repeat_n_times", {}, {{"times", length}}, {{"DO", loop}}));
        }
        else if (pointer(a)) {
            auto t = canonicalType(a);
            auto element =
                t.kind == CXType_ConstantArray ? clang_getArrayElementType(t) : clang_getPointeeType(t);
            if (element.kind != CXType_Char_S && element.kind != CXType_UChar &&
                element.kind != CXType_SChar)
                fail(a, "cout 暂不支持指针地址格式化");
            print(asText(a, out), out);
        } else if (type(a) == CXType_Char_S || type(a) == CXType_UChar || type(a) == CXType_SChar)
            print(mem.charAt(expr(a, out)), out);
        else
            print(expr(a, out), out);
    }
    void format(C c, Code &out) {
        bool read = name(c) == "scanf";
        auto v = args(c);
        if (v.empty() || strip(v[0]).kind != CXCursor_StringLiteral)
            fail(c, "需要常量格式串");
        string fmt = constant(strip(v[0])).get<string>(), part;
        size_t i = 1;
        // Evaluate all printf arguments before any output from this call. Use
        // a separate block sequence for rendering (including %s RAM reads).
        Code render;
        for (size_t j = 0; j < fmt.size(); ++j) {
            char ch = fmt[j];
            if (ch != '%') {
                if (read && !isspace((unsigned char)ch))
                    fail(c, "scanf 只支持空格分隔的数值");
                part += ch;
                continue;
            }
            ++j;
            if (j < fmt.size() && fmt[j] == '%' && !read) {
                part += '%';
                continue;
            }
            if (!read && !part.empty())
                print(part, render);
            part.clear();
            if (fmt.compare(j, 3, "lld") == 0)
                j += 2;
            if (read && fmt.compare(j, 2, "lf") == 0)
                j++;
            if (i >= v.size() || j >= fmt.size() ||
                string(read ? "diuf" : "disgcuoxX").find(fmt[j]) == string::npos)
                fail(c, "仅支持 printf 的 %d %i %lld %u %o %x %X %s %c %g %% 或 scanf 的 %d %i %u %lld "
                        "%f %lf");
            C arg = v[i++];
            if (read) {
                arg = strip(arg);
                if (arg.kind != CXCursor_UnaryOperator || unary(arg) != CXUnaryOperator_AddrOf)
                    fail(arg, "scanf 需要 &变量");
                input(kids(arg).at(0), out);
            } else if (fmt[j] == 's') {
                if (strip(arg).kind == CXCursor_StringLiteral)
                    print(constant(strip(arg)), render);
                else {
                    if (!pointer(arg))
                        fail(arg, "%s 需要字符指针");
                    auto addr = capture(out, pointerExpr(arg, out));
                    print(mem.routine("display").call({addr}, true), render);
                }
            } else {
                auto val = capture(out, expr(arg, out));
                if (fmt[j] == 'c')
                    val = mem.charAt(val);
                else if (fmt[j] == 'u')
                    val = Integers::wrap(val, CXType_UInt);
                else if (fmt[j] == 'x' || fmt[j] == 'X' || fmt[j] == 'o')
                    val = integers.digits(val, fmt[j] == 'o' ? 8 : 16, fmt[j] == 'X');
                print(val, render);
            }
        }
        if (!read && !part.empty())
            print(part, render);
        if (i != v.size())
            fail(c, "格式串与参数数量不匹配");
        out.insert(out.end(), render.begin(), render.end());
    }
    void selectionInit(C c, Nodes &v, Code &out) {
        if (v.size() < 2)
            fail(c, "不完整的条件语句");
        if (v.front().kind == CXCursor_DeclStmt || !separators(c).empty()) {
            if (v.size() >= 3) {
                statement(v.front(), out);
                v.erase(v.begin());
            }
        }
        if (!v.empty() && v.front().kind == CXCursor_VarDecl) {
            declare(v.front(), out);
            v.erase(v.begin());
        }
    }
    void switchStmt(C c, Code &out) {
        auto v = kids(c);
        if (!separators(c).empty())
            fail(c, "无法展开 switch 初始化语句，请将其移到 switch 之前");
        selectionInit(c, v, out);
        if (v.size() != 2)
            fail(c, "不支持这个 switch 条件");
        auto value = expr(v.at(0), out);
        auto subject = tmp(), first = tmp();
        out.push_back(setv(subject, value));
        auto cases = v.back().kind == CXCursor_CompoundStmt ? kids(v.back()) : Nodes{v.back()};
        Code dispatch, arms;
        int label = 0, otherwise = -1;
        ++switchDepth;
        auto oldBreak = breakMark;
        breakMark = cleanups.size();
        Code group;
        auto flush = [&]() {
            if (group.empty())
                return;
            arms.push_back(choose(cmp("LTE", getv(first), label), group));
            group.clear();
        };
        for (auto part : cases) {
            while (part.kind == CXCursor_CaseStmt || part.kind == CXCursor_DefaultStmt) {
                flush();
                ++label;
                Nodes sub = kids(part);
                if (part.kind == CXCursor_DefaultStmt) {
                    otherwise = label;
                    if (sub.size() != 1)
                        fail(part, "不支持此 default");
                } else {
                    if (sub.size() != 2)
                        fail(part, "不支持 case 范围");
                    J n = constant(sub.front());
                    if (!n.is_number())
                        fail(part, "case 需要整数常量");
                    dispatch.push_back(
                        choose(cmp("EQ", getv(subject), Integers::wrap(n, type(v.front()))),
                               {setv(first, label)}));
                }
                part = sub.back();
            }
            if (!label)
                fail(part, "请把 switch 的语句放在 case 或 default 后");
            statement(part, group);
        }
        if (cleanups.size() > breakMark)
            fail(c, "请在 case 中用花括号包围需析构的对象");
        flush();
        breakMark = oldBreak;
        --switchDepth;
        // Choose the first matching group before executing any body. This is
        // essential when default comes before a matching case with fallthrough.
        out.push_back(setv(first, otherwise < 0 ? label + 1 : otherwise));
        out.insert(out.end(), dispatch.begin(), dispatch.end());
        if (!arms.empty())
            out.push_back(block("repeat_n_times", {}, {{"times", 1}}, {{"DO", arms}}));
        if (switchDepth && !skip.empty() && hasContinue(c))
            out.push_back(choose(cmp("EQ", getv(skip), 1), {block("break")}));
    }
    void loop(C c, Code &out) {
        auto v = kids(c);
        bool isfor = c.kind == CXCursor_ForStmt, post = c.kind == CXCursor_DoStmt;
        C body = post ? v.at(0) : v.back();
        Code test, step, bodyCode;
        J cond;
        if (c.kind == CXCursor_CXXForRangeStmt) {
            cond = rangeHeader(c, v, out, step, bodyCode);
        } else if (isfor) {
            if (v.size() == 4) {
                statement(v[0], out);
                cond = condition(v[1], test);
                statement(v[2], step);
            } else if (v.size() != 1) {
                auto sep = separators(c);
                if (sep.size() != 2)
                    fail(c, "不能定位 for 头部的分号");
                set<int> used;
                for (size_t i = 0; i + 1 < v.size(); ++i) {
                    auto at = offset(clang_getRangeStart(clang_getCursorExtent(v[i])));
                    int section = (at > sep[0]) + (at > sep[1]);
                    if (!used.insert(section).second)
                        fail(v[i], "for 头部含不支持的声明或宏");
                    if (section == 0)
                        statement(v[i], out);
                    if (section == 1)
                        cond = condition(v[i], test);
                    if (section == 2)
                        statement(v[i], step);
                }
            }
        } else {
            if (v.size() != 2)
                fail(c, "暂不支持循环条件内的变量声明");
            cond = condition(post ? v.at(1) : v.at(0), test);
        }
        auto prior = skip;
        auto outer = switchDepth;
        switchDepth = 0;
        skip = hasContinue(body) ? tmp() : "";
        if (!skip.empty())
            bodyCode.push_back(setv(skip, 0));
        auto oldBreak = breakMark, oldContinue = continueMark;
        breakMark = continueMark = cleanups.size();
        scoped(body, bodyCode);
        breakMark = oldBreak;
        continueMark = oldContinue;
        switchDepth = outer;
        skip = prior;
        bodyCode.insert(bodyCode.end(), step.begin(), step.end());
        if (post || !test.empty()) {
            test.push_back(choose(neg(cond), {block("break")}));
            bodyCode.insert(post ? bodyCode.end() : bodyCode.begin(), test.begin(), test.end());
            cond = nullptr;
        }
        if (cond.is_null())
            out.push_back(block("repeat_forever", {}, {}, {{"DO", bodyCode}}));
        else
            out.push_back(
                block("repeat_forever_until", {}, {{"condition", neg(cond)}}, {{"DO", bodyCode}}));
    }
    void statement(C c, Code &out) {
        Nodes v = kids(c);
        switch (c.kind) {
        case CXCursor_NullStmt:
        case CXCursor_StaticAssert: // Clang has already checked the assertion.
            return;
        case CXCursor_CompoundStmt: {
            auto mark = cleanups.size();
            bool guard = false;
            for (auto a : v) {
                if (guard) {
                    Code guarded;
                    statement(a, guarded);
                    out.push_back(choose(cmp("EQ", getv(skip), 0), guarded));
                } else
                    statement(a, out);
                if (!skip.empty() && hasContinue(a))
                    guard = true;
            }
            closeScope(mark, out);
            return;
        }
        case CXCursor_DeclStmt:
            for (auto a : v) {
                if (a.kind == CXCursor_StaticAssert || a.kind == CXCursor_UsingDeclaration ||
                    a.kind == CXCursor_UsingDirective ||
                    a.kind == CXCursor_TypeAliasDecl || a.kind == CXCursor_StructDecl ||
                    a.kind == CXCursor_UnionDecl || a.kind == CXCursor_TypedefDecl)
                    continue;
                if (a.kind != CXCursor_VarDecl)
                    fail(a, "此声明不受支持");
                declare(a, out);
            }
            return;
        case CXCursor_IfStmt: {
            auto mark = cleanups.size();
            selectionInit(c, v, out);
            if (v.size() < 2 || v.size() > 3)
                fail(c, "不支持这种 if");
            auto cond = condition(v[0], out);
            Code yes, no;
            scoped(v[1], yes);
            if (v.size() == 3)
                scoped(v[2], no);
            out.push_back(choose(cond, yes, no));
            closeScope(mark, out);
            return;
        }
        case CXCursor_SwitchStmt: {
            auto mark = cleanups.size();
            switchStmt(c, out);
            closeScope(mark, out);
            return;
        }
        case CXCursor_CXXForRangeStmt:
        case CXCursor_ForStmt:
        case CXCursor_WhileStmt:
        case CXCursor_DoStmt: {
            auto mark = cleanups.size();
            loop(c, out);
            closeScope(mark, out);
            return;
        }
        case CXCursor_BreakStmt:
            unwind(breakMark, out);
            out.push_back(block("break"));
            return;
        case CXCursor_ContinueStmt:
            if (skip.empty())
                fail(c, "continue 缺少循环上下文");
            unwind(continueMark, out);
            out.push_back(setv(skip, 1));
            if (switchDepth)
                out.push_back(block("break"));
            return;
        case CXCursor_ReturnStmt: {
            if (current == entry && !nestedMain)
                fail(c, "main 入口返回位置异常");
            auto ret = resultType(definitions.at(current));
            J x;
            if (ret.kind == CXType_Void) {
                if (!v.empty())
                    statement(v.front(), out);
                x = 0;
            } else if (ret.kind == CXType_LValueReference) {
                if (!stableLvalue(v.at(0), clang_getPointeeType(ret)))
                    fail(c, "不能返回临时量或无法验证的引用");
                x = address(v.at(0), out);
            } else if (ret.kind == CXType_Record) {
                auto src = recordSource(v.at(0), out);
                x = Memory::arg("__result_addr");
                recordCopy(c, ret, x, src, out);
            } else
                x = v.empty()                    ? J(0)
                    : ret.kind == CXType_Pointer ? pointerExpr(v.front(), out)
                                                 : expr(v.front(), out);
            if (!cleanups.empty()) {
                x = capture(out, x);
                unwind(0, out);
            }
            out.push_back(
                block("procedures_2_return_value", {}, {{"VALUE", x}}, {}, mut(" items=\"1\"")));
            return;
        }
        case CXCursor_UnaryOperator: {
            auto u = unary(c);
            if (u >= CXUnaryOperator_PostInc && u <= CXUnaryOperator_PreDec) {
                auto t = target(v.at(0), out, true);
                auto result =
                    op(u == CXUnaryOperator_PreInc || u == CXUnaryOperator_PostInc ? "ADD" : "MINUS",
                       t.read(), pointer(v.at(0)) ? stride(v.at(0)) : 1);
                out.push_back(
                    t.write(Integers::assigned(signedResult(c, out, result, type(v[0])), type(v[0]))));
                return;
            }
            break;
        }
        case CXCursor_CallExpr: {
            auto n = name(c);
            if (auto sig = indirect(c)) {
                auto value = invokeIndirect(c, *sig, out, false);
                if (clang_getCanonicalType(clang_getResultType(*sig)).kind != CXType_Record)
                    out.push_back(value);
            } else if ((n == "__bcm_assert" || n == "abort") && !funcs.contains(ref(c)) &&
                       clang_Location_isInSystemHeader(clang_getCursorLocation(clang_getCursorReferenced(c)))) {
                if (n == "__bcm_assert")
                    assertion(c, out);
                else {
                    auto stop = halt("abort " + site(c) + " 主动终止");
                    out.insert(out.end(), stop.begin(), stop.end());
                }
            } else if (copyAssignment(c) && !funcs.contains(ref(c)))
                assignRecord(c, out);
            else if (funcs.contains(ref(c)) && resultType(definitions.at(ref(c))).kind == CXType_Record)
                invoke(c, out, false);
            else if (funcs.contains(ref(c)) || Memory::builtin(n))
                out.push_back(call(c, out, false));
            else if (VirtualDisk::accepts(n))
                call(c, out, false);
            else if (n == "operator<<" || n == "operator>>")
                stream(c, out);
            else if (n == "printf" || n == "scanf")
                format(c, out);
            else if (n == "puts") {
                print(asText(args(c).at(0), out), out);
                print("\n", out);
            } else
                out.push_back(call(c, out, false));
            return;
        }
        case CXCursor_UnexposedExpr:
        case CXCursor_ParenExpr:
            if (v.size() == 1) {
                statement(v[0], out);
                return;
            }
            break;
        case CXCursor_BinaryOperator:
        case CXCursor_CompoundAssignOperator:
            if (binary(c) == ",") {
                statement(v.at(0), out);
                statement(v.at(1), out);
                return;
            }
            if (binary(c) == "=" || c.kind == CXCursor_CompoundAssignOperator) {
                expr(c, out);
                return;
            }
            break;
        case CXCursor_ConditionalOperator: {
            auto test = condition(v.at(0), out);
            Code yes, no;
            statement(v.at(1), yes);
            statement(v.at(2), no);
            out.push_back(choose(test, yes, no));
            return;
        }
        case CXCursor_CStyleCastExpr:
        case CXCursor_CXXStaticCastExpr:
            if (type(c) == CXType_Void && v.size() == 1) {
                if (strip(v[0]).kind == CXCursor_IntegerLiteral)
                    return; // Includes the NDEBUG expansion ((void)0).
                statement(v[0], out);
                return;
            }
            break;
        default:
            break;
        }
        fail(c, "不支持这种语句");
    }
    bool backEdge(unsigned start, unsigned node, set<unsigned> &seen) {
        if (!seen.insert(node).second)
            return false;
        for (auto to : deps[node])
            if (to == start || (funcs.contains(to) && backEdge(start, to, seen)))
                return true;
        return false;
    }
    void prepareParams(C c, Code &body) {
        for (auto a : args(c)) {
            auto k = key(a);
            J value = block("procedures_2_parameter", {{"param_name", name(a)}});
            if (type(a) == CXType_LValueReference || type(a) == CXType_Record) {
                params.erase(k);
                mem.addresses[k] = value;
            } else if (mem.taken.contains(k)) {
                params.erase(k);
                auto width = Memory::width(a, canonicalType(a));
                mem.addresses[k] = allocateLocal(a, abs(width));
                body.push_back(mem.store(mem.addresses[k], width, value));
            } else if (mutableParams.contains(k)) {
                params.erase(k);
                vars[k] = local(name(a) + "_arg");
                body.push_back(setv(vars[k], value));
            }
        }
    }
    // Wrapping the function, rather than rewriting individual return statements,
    // ensures every early return restores exactly one activation record.
    void wrapRecursive(C c, const Code &body, Code &defs, Code &globals) {
        auto &fn = funcs.at(current);
        Func impl{"frame_" + fn.name};
        impl.params = fn.params;
        Code args;
        for (auto &n : fn.params)
            args.push_back(block("procedures_2_parameter", {{"param_name", n}}));
        globals.push_back(setv(depth, 0));
        Code overflow = halt("Stack overflow: " + fn.name);
        overflow.push_back(VirtualDisk::result(0));
        Code wrapper = {choose(cmp("GTE", getv(depth), levels), overflow)};
        Code restore;
        if (!locals.empty()) {
            if (locals.size() > 256)
                fail(c, "递归函数的局部槽位超过 256");
            auto stack = p.var("stack_" + fn.name, int(locals.size()) * levels);
            for (int i = 0; i < int(locals.size()); ++i) {
                J index = op("ADD", op("MULTIPLY", getv(depth), int(locals.size())), i + 1);
                wrapper.push_back(item(stack, index, getv(locals[i])));
                restore.push_back(setv(locals[i], item(stack, index)));
            }
        }
        wrapper.push_back(setv(depth, op("ADD", getv(depth), 1)));
        bool returns = clang_getCursorResultType(c).kind != CXType_Void;
        auto result = p.var("ret_" + fn.name);
        auto call = impl.call(args, returns);
        wrapper.push_back(returns ? setv(result, call) : call);
        wrapper.push_back(setv(depth, op("MINUS", getv(depth), 1)));
        wrapper.insert(wrapper.end(), restore.begin(), restore.end());
        if (returns)
            wrapper.push_back(VirtualDisk::result(getv(result)));
        defs.push_back(fn.define(wrapper));
        defs.push_back(impl.define(body));
    }
    J compile(C root, string title) {
        Code main, defs, globals;
        Nodes bodies, globalDecls;
        set<string> names;
        Nodes declarations;
        collectDefinitions(root, declarations);
        linkImplementations(declarations);
        for (auto c : declarations) {
            if (c.kind == CXCursor_VarDecl) {
                if (clang_Cursor_getStorageClass(c) == CX_SC_Extern && !clang_isCursorDefinition(c))
                    continue;
                scanAddresses(c);
                globalDecls.push_back(c);
                continue;
            }
            if (c.kind == CXCursor_StructDecl || c.kind == CXCursor_UnionDecl)
                continue;
            if (c.kind == CXCursor_StaticAssert || c.kind == CXCursor_UsingDirective ||
                c.kind == CXCursor_UsingDeclaration ||
                c.kind == CXCursor_TypedefDecl || c.kind == CXCursor_EnumDecl ||
                c.kind == CXCursor_TypeAliasDecl)
                continue;
            if (c.kind != CXCursor_FunctionDecl && c.kind != CXCursor_CXXMethod &&
                c.kind != CXCursor_Constructor && c.kind != CXCursor_Destructor)
                fail(c, "文件级声明不受支持");
            if (!clang_isCursorDefinition(c))
                continue;
            if ((c.kind == CXCursor_CXXMethod || c.kind == CXCursor_Destructor) && clang_CXXMethod_isVirtual(c))
                fail(c, "暂不支持虚函数");
            if (clang_Cursor_isVariadic(c))
                fail(c, "暂不支持用户定义的可变参数函数");
            current = key(c);
            definitions[current] = c;
            scanAddresses(c);
            current = 0;
            auto n = name(c);
            auto k = key(c);
            string unique = n;
            if (c.kind == CXCursor_Constructor || c.kind == CXCursor_Destructor)
                unique = name(clang_getCursorSemanticParent(c)) +
                         (c.kind == CXCursor_Constructor ? "_init" : "_destroy");
            if (lambdas.contains(k))
                unique = "lambda";
            else if (c.kind == CXCursor_CXXMethod)
                unique = name(clang_getCursorSemanticParent(c)) + "_" + n;
            string base = unique;
            for (int index = 2; !names.insert(unique).second; ++index)
                unique = base + "_" + to_string(index);
            auto ty = clang_getCanonicalType(clang_getCursorResultType(c)).kind;
            if (ty != CXType_Void && !scalar(ty) && ty != CXType_Pointer &&
                ty != CXType_LValueReference && ty != CXType_Record)
                fail(c, "不支持此函数返回类型");
            bool isEntry =
                n == "main" && clang_getCursorSemanticParent(c).kind == CXCursor_TranslationUnit;
            if (isEntry)
                entry = k;
            Func f{unique};
            if (ty == CXType_Record) {
                recordSize(c, resultType(c));
                f.params.push_back("__result_addr");
            }
            if (lambdas.contains(k)) {
                if (lambdas.at(k).hasThis)
                    f.params.push_back("this");
                for (auto &field : lambdas.at(k).fields)
                    f.params.push_back("__capture_" + name(field.decl));
            } else if (instance(c))
                f.params.push_back("this");
            for (auto a : args(c)) {
                if (isEntry ||
                    (!scalar(type(a)) && type(a) != CXType_Pointer && type(a) != CXType_IncompleteArray &&
                     type(a) != CXType_LValueReference && type(a) != CXType_Record) ||
                    name(a).empty() || name(a) == "__result_addr" || name(a).starts_with("__capture_"))
                    fail(a, "需要具名数值、引用、记录或指针形参；main 不带参数");
                params[key(a)] = name(a);
                f.params.push_back(name(a));
            }
            if (!isEntry) {
                funcs[k] = f;
                if (!instance(c) || (lambdas.contains(k) && lambdas.at(k).convertible)) {
                    tokens[k] = 65536 + int(tokens.size());
                    if (lambdas.contains(k))
                        referencedFunctions.insert(k);
                }
            }
            bodies.push_back(c);
        }
        if (!entry)
            throw runtime_error("缺少 main 函数定义");
        linkCallbacks();
        for (auto &[k, f] : funcs) {
            set<unsigned> seen;
            if (backEdge(k, k, seen))
                recursive.insert(k);
        }
        for (auto c : globalDecls)
            declare(c, globals);
        for (auto c : bodies) {
            current = key(c);
            cleanups.clear();
            captured.clear();
            if (lambdas.contains(current))
                for (auto &field : lambdas.at(current).fields)
                    captured[key(field.decl)] = Memory::arg("__capture_" + name(field.decl));
            locals.clear();
            depth = recursive.contains(current) ? p.var("depth_" + name(c)) : "";
            auto v = kids(c);
            if (v.empty() || v.back().kind != CXCursor_CompoundStmt)
                fail(c, "函数体不受支持");
            Code body;
            auto lines = kids(v.back());
            if (current == entry) {
                bool ret = !lines.empty() && lines.back().kind == CXCursor_ReturnStmt;
                nestedMain = any_of(lines.begin(), lines.end() - int(ret), hasReturn);
                if (nestedMain) {
                    statement(v.back(), body);
                    if (!ret)
                        body.push_back(VirtualDisk::result(0));
                    Func mainBody{"__entry_main"};
                    defs.push_back(mainBody.define(body));
                    main.push_back(setv(p.var("返回值", 0, true), mainBody.call({}, true)));
                    nestedMain = false;
                    continue;
                }
                for (size_t i = 0; i < lines.size() - size_t(ret); i++)
                    statement(lines[i], main);
                if (ret) {
                    auto rv = kids(lines.back());
                    if (!rv.empty()) {
                        J value = expr(rv.front(), main);
                        if (!value.is_number() || value != 0)
                            main.push_back(setv(p.var("返回值", 0, true), value));
                    }
                }
                closeScope(0, main);
            } else {
                prepareParams(c, body);
                if (c.kind == CXCursor_Constructor)
                    initMembers(c, body);
                statement(v.back(), body);
                if (depth.empty())
                    defs.push_back(funcs.at(current).define(body));
                else
                    wrapRecursive(c, body, defs, globals);
            }
        }
        main.insert(main.end(), atExit.rbegin(), atExit.rend());
        if (!output.empty()) {
            globals.insert(globals.begin(), setv(output, ""));
            main.push_back(say(getv(output)));
        }
        disk.finish(p, globals, defs);
        if (!ramEnd.empty())
            startup.push_back(setv(ramEnd, mem.next));
        globals.insert(globals.begin(), startup.begin(), startup.end());
        mem.finish(globals, defs);
        defs.insert(defs.end(), integers.defs.begin(), integers.defs.end());
        defs.insert(defs.end(), routerDefs.begin(), routerDefs.end());
        globals.insert(globals.end(), main.begin(), main.end());
        return p.build(title, globals, defs);
    }
};

struct Parser {
    CXIndex index = clang_createIndex(0, 0);
    CXTranslationUnit tu = nullptr;
    // libclang can omit a C++17 switch init-statement from the child cursors.
    // After validating the original scope, desugar in memory, never on disk.
    string liftSwitchInit(const string &file) {
        vector<C> switches;
        clang_visitChildren(
            clang_getTranslationUnitCursor(tu),
            [](C x, C, CXClientData p) {
                if (!clang_Location_isFromMainFile(clang_getCursorLocation(x)))
                    return CXChildVisit_Continue;
                if (x.kind == CXCursor_SwitchStmt)
                    static_cast<vector<C> *>(p)->push_back(x);
                return CXChildVisit_Recurse;
            },
            &switches);
        if (switches.empty())
            return {};
        size_t len = 0;
        const char *data = clang_getFileContents(tu, clang_getFile(tu, file.c_str()), &len);
        if (!data)
            throw runtime_error("无法读取 switch 源文本");
        string code(data, len);
        map<size_t, string, greater<size_t>> insert;
        for (C stmt : switches) {
            auto cuts = separators(stmt);
            if (cuts.empty())
                continue;
            auto range = clang_getCursorExtent(stmt);
            size_t start = offset(clang_getRangeStart(range)), end = offset(clang_getRangeEnd(range));
            size_t sep = cuts.front(), open = code.find_first_not_of(" \t\r\n", start + 6);
            if (cuts.size() != 1 || open >= sep || sep >= end || end > len ||
                code.compare(start, 6, "switch") || code[open] != '(' || code[sep] != ';' ||
                code[end - 1] != '}' || kids(stmt).back().kind != CXCursor_CompoundStmt)
                fail(stmt, "带初始化的 switch 请用直接书写的 switch (...) { ... }");
            code.replace(start, 6, "{     ");
            code[open] = ' ';
            insert[sep + 1] = "switch(";
            insert[end] = "}";
        }
        if (insert.empty())
            return {};
        for (auto &[pos, text] : insert)
            code.insert(pos, text);
        return code;
    }
    ~Parser() {
        if (tu)
            clang_disposeTranslationUnit(tu);
        if (index)
            clang_disposeIndex(index);
    }
    C parse(const fs::path &src, const fs::path &headers) {
        string file = utf8(src), inc = utf8(headers);
        auto ext = utf8(src.extension());
        bool c = ext == ".c";
        if (!c && ext != ".cpp" && ext != ".cc" && ext != ".cxx" && ext != ".C")
            throw runtime_error("仅接受 .c .cpp .cc .cxx .C");
        if (!fs::is_regular_file(src))
            throw runtime_error("找不到源文件: " + file);
        const char *args[] = {"-x",
                              c ? "c" : "c++",
                              c ? "-std=c17" : "-std=c++17",
                              "-fno-builtin",
                              "-nostdinc",
                              "-fsyntax-only",
                              "-Werror=return-type",
                              "-Werror=return-stack-address",
                              "-Werror=division-by-zero",
                              "-Werror=shift-count-negative",
                              "-Werror=shift-count-overflow",
                              "-Werror=array-bounds",
                              "-isystem",
                              inc.c_str()};
        if (!index || clang_parseTranslationUnit2(index, file.c_str(), args, int(size(args)), nullptr, 0,
                                                  CXTranslationUnit_None, &tu) != CXError_Success)
            throw runtime_error("Clang 无法解析 " + file);
        auto validate = [&]() {
            bool bad = false;
            for (unsigned i = 0; i < clang_getNumDiagnostics(tu); i++) {
                auto x = clang_getDiagnostic(tu, i);
                if (clang_getDiagnosticSeverity(x) >= CXDiagnostic_Error)
                    bad = true;
                cerr << str(clang_formatDiagnostic(x, clang_defaultDiagnosticDisplayOptions())) << "\n";
                clang_disposeDiagnostic(x);
            }
            if (bad)
                throw runtime_error("Clang 语法或类型检查失败");
        };
        validate();
        if (!c) {
            auto code = liftSwitchInit(file);
            if (!code.empty()) {
                CXUnsavedFile overlay{file.c_str(), code.c_str(),
                                      static_cast<unsigned long>(code.size())};
                if (clang_reparseTranslationUnit(tu, 1, &overlay, clang_defaultReparseOptions(tu)))
                    throw runtime_error("无法重新分析 switch 初始化语句");
                validate();
            }
        }
        return clang_getTranslationUnitCursor(tu);
    }
};
int run(int argc, wchar_t **argv) {
    SetConsoleOutputCP(CP_UTF8);
    try {
        fs::path src, dest;
        Compiler compiler;
        bool force = false, check = false;
        for (int i = 1; i < argc; i++) {
            wstring a = argv[i];
            if (a == L"--watch-vars")
                compiler.monitor = true;
            else if (a == L"--check-ub")
                compiler.mem.checked = compiler.checkUB = true;
            else if (a == L"--force")
                force = true;
            else if (a == L"--check")
                check = true;
            else if (a == L"-o" && i + 1 < argc)
                dest = argv[++i];
            else if (a == L"--help" || a == L"-h") {
                src.clear();
                break;
            } else if (!a.empty() && a[0] != '-' && src.empty())
                src = a;
            else
                throw runtime_error("未知或缺少参数");
        }
        if (src.empty()) {
            cout << "cpp2bcm4 0.6 | C17 / C++17 subset -> Kitten 4\n"
                 << "cpp2bcm4 main.cpp [-o game.bcm4] [--watch-vars] [--force] [--check] [--check-ub]\n";
            return argc == 1 ? 1 : 0;
        }
        src = fs::absolute(src);
        compiler.cxx = src.extension() != L".c";
        if (dest.empty()) {
            dest = src;
            dest.replace_extension(".bcm4");
        }
        if (dest.extension() != L".bcm4")
            throw runtime_error("输出文件扩展名必须为 .bcm4");
        wchar_t path[32768];
        DWORD len = GetModuleFileNameW(nullptr, path, 32768);
        if (!len || len >= 32768)
            throw runtime_error("无法定位内置头文件");
        Parser parser;
        auto root = parser.parse(src, fs::path(path).parent_path() / "include");
        auto result = compiler.compile(root, utf8(src.stem()));
        string data = result.dump();
        if (!check) {
            if (fs::exists(dest) && !force)
                throw runtime_error("文件已存在，请改名或用 --force: " + utf8(dest));
            auto tmp = dest;
            tmp += L"." + fs::path(id()).wstring() + L".tmp";
            try {
                ofstream os(tmp, ios::binary);
                os.exceptions(ios::badbit | ios::failbit);
                os.write(data.data(), data.size());
                os.close();
                if (!MoveFileExW(tmp.c_str(), dest.c_str(), force ? MOVEFILE_REPLACE_EXISTING : 0))
                    throw runtime_error("无法写入输出文件");
            } catch (...) {
                error_code ec;
                fs::remove(tmp, ec);
                throw;
            }
        }
        cout << (check ? "CHECK OK" : utf8(dest)) << " | " << compiler.p.blocks.size()
             << " blocks (incl. shadows), " << compiler.p.vars.size() << " data, "
             << count_if(compiler.p.blocks.begin(), compiler.p.blocks.end(),
                         [](const J &b) { return b.at("type") == "procedures_2_defnoreturn"; })
             << " functions\n";
        return 0;
    } catch (const exception &e) {
        cerr << "cpp2bcm4: " << e.what() << "\n";
        return 1;
    }
}
