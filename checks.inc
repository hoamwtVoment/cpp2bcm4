// Optional source-level diagnostics, emitted as ordinary Kitten control blocks.
// These are specific checks, not a complete implementation of UBSan.
bool checkUB = false, cxx = false;
string ramEnd, errorSlot;
string site(C c) {
    unsigned line = 0, column = 0;
    clang_getExpansionLocation(clang_getCursorLocation(c), nullptr, &line, &column, nullptr);
    return to_string(line) + ":" + to_string(column);
}
// The engine's speech bubble is temporary. Keep the last diagnostic in
// an ordinary project variable too, without covering the user's stage.
Code halt(J message) {
    if (errorSlot.empty()) {
        errorSlot = p.var("运行时错误");
        p.vars.at(errorSlot)["value"] = "";
        startup.push_back(setv(errorSlot, ""));
    }
    return {setv(errorSlot, message), say(getv(errorSlot), 10), block("stop", {{"scope", "0"}})};
}
void trap(C c, Code &out, J when, string reason) {
    out.push_back(choose(when, halt("UB " + site(c) + " " + reason)));
}
void assertion(C c, Code &out) {
    auto a = args(c);
    if (a.size() != 2 || strip(a[1]).kind != CXCursor_StringLiteral)
        fail(c, "assert 需要条件和表达式文本");
    auto test = condition(a[0], out);
    auto exprText = constant(strip(a[1])).get<string>();
    auto caller = definitions.contains(current) ? name(definitions.at(current)) : "global";
    CXFile file = nullptr;
    clang_getExpansionLocation(clang_getCursorLocation(c), &file, nullptr, nullptr, nullptr);
    auto base = file ? utf8(fs::u8path(str(clang_getFileName(file))).filename()) : "input";
    out.push_back(choose(neg(test), halt("assert " + base + ":" + site(c) + " " + caller + ": " + exprText)));
}
bool signed32(CXTypeKind k) { return k == CXType_Int || k == CXType_Long; }
J checkedShift(C c, Code &out, string o, J a, J b, CXTypeKind k) {
    if (Integers::bits(k) != 32)
        fail(c, "移位只支持提升后为 32 位的整数");
    // A C++17 shift sequences its left operand before its right operand.
    if (b.is_number()) {
        if (b < 0 || b >= 32)
            fail(c, "32 位移位计数应在 0～31");
    } else {
        b = capture(out, b);
        trap(c, out, VirtualDisk::either(cmp("LT", b, 0), cmp("GTE", b, 32)), "移位计数超出范围");
    }
    if (checkUB && o == "<<" && signed32(k)) {
        a = capture(out, a);
        trap(c, out, cmp("LT", a, 0), "负数左移");
        // C++17 tests representability in the corresponding unsigned type.
        J bound = cxx ? 4294967295LL : 2147483647LL;
        trap(c, out, cmp("GT", a, op("DIVIDE", bound, op("POWER", 2, b))), "有符号左移溢出");
    }
    return integers.shift(c, o, a, b, k);
}
J signedResult(C c, Code &out, J val, CXTypeKind k) {
    if (!checkUB || !signed32(k))
        return val;
    val = capture(out, val);
    trap(c, out, VirtualDisk::either(cmp("LT", val, -2147483648LL), cmp("GT", val, 2147483647)),
         "有符号整数溢出");
    return val;
}
J checkedIndex(C c, J ix, int count, Code &out) {
    if (ix.is_number()) {
        if (ix < 0 || ix >= count)
            fail(c, "数组下标越界");
    } else if (checkUB) {
        ix = capture(out, ix);
        trap(c, out, VirtualDisk::either(cmp("LT", ix, 0), cmp("GTE", ix, count)), "数组下标越界");
    }
    return ix;
}
J checkedAddress(C c, J ptr, int width, Code &out, bool release = false) {
    if (!checkUB)
        return ptr;
    ptr = capture(out, ptr);
    auto heapValid = mem.routine("valid_heap").call({ptr, abs(width), int(release)}, true);
    if (release) {
        trap(c, out, VirtualDisk::both(cmp("NEQ", ptr, 0), cmp("EQ", heapValid, 0)),
             "释放地址无效或重复释放");
    } else {
        if (ramEnd.empty())
            ramEnd = p.var("RAM_end");
        trap(c, out, cmp("EQ", ptr, 0), "空指针解引用");
        trap(c, out,
             VirtualDisk::either(cmp("LT", ptr, Memory::first),
                                 cmp("GT", op("ADD", ptr, abs(width)), getv(ramEnd))),
             "地址超出虚拟内存");
        Code verify;
        trap(c, verify, cmp("EQ", heapValid, 0), "堆越界或释放后访问");
        out.push_back(choose(cmp("LT", ptr, Memory::limit), verify));
    }
    return ptr;
}
