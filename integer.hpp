#pragma once
// Lower integral conversions and operators without relying on JavaScript bitwise
// operators. Block values are doubles, so a direct 32x32 product is not exact.
struct Integers {
    Project &p;
    map<string, Func> helpers;
    Code defs;
    explicit Integers(Project &project) : p(project) {}
    static bool uns(CXTypeKind k) {
        return k == CXType_UChar || k == CXType_UShort || k == CXType_UInt || k == CXType_ULong ||
               k == CXType_ULongLong;
    }
    static int bits(CXTypeKind k) {
        switch (k) {
        case CXType_SChar:
        case CXType_Char_S:
        case CXType_UChar:
            return 8;
        case CXType_Short:
        case CXType_UShort:
            return 16;
        case CXType_Int:
        case CXType_UInt:
        case CXType_Long:
        case CXType_ULong:
            return 32;
        case CXType_LongLong:
        case CXType_ULongLong:
            return 64;
        default:
            return 0;
        }
    }
    static J add(J a, J b) { return op("ADD", a, b); }
    static J sub(J a, J b) { return op("MINUS", a, b); }
    static J mul(J a, J b) { return op("MULTIPLY", a, b); }
    static J divFloor(J a, J b) { return Memory::round(op("DIVIDE", a, b)); }
    static J rem(J a, J b) { return Memory::mod(a, b); }
    static J arg(string n) { return VirtualDisk::param(n); }
    static J ret(J x) { return VirtualDisk::result(x); }
    // This works for engines with either signed remainder or Euclidean modulo.
    static J wrap(J x, CXTypeKind k) {
        int w = bits(k);
        if (w == 0 || w > 32)
            return x;
        long long range = 1LL << w, mid = range / 2;
        if (x.is_number()) {
            auto v = static_cast<long long>(x.get<double>()) & (range - 1);
            return !uns(k) && v >= mid ? v - range : v;
        }
        auto u = rem(add(rem(x, range), range), range);
        return uns(k) ? u : sub(rem(add(u, mid), range), mid);
    }
    static J narrow(J v, CXTypeKind from, CXTypeKind to) {
        if (!bits(to) || bits(to) > 32 || from == to)
            return v;
        if (bits(from) && bits(from) < bits(to) && (!uns(to) || uns(from)))
            return v;
        return wrap(v, to);
    }
    static J assigned(J v, CXTypeKind k) {
        if (uns(k) || bits(k) == 8 || bits(k) == 16)
            return wrap(v, k);
        return v;
    }
    Func create(string name, vector<string> params, Code body) {
        Func f{name};
        f.params = params;
        defs.push_back(f.define(body));
        helpers[name] = f;
        return f;
    }
    J product(J left, J right) {
        // low 32 bits = lo*lo + (cross mod 2^16)*2^16. All partial products
        // and sums stay below 2^34, even for 0xffffffff * 0xffffffff.
        string name = "uint32_mul";
        if (!helpers.contains(name)) {
            J a = arg("a"), b = arg("b"), lo = rem(a, 65536), hi = divFloor(a, 65536);
            J low = mul(lo, rem(b, 65536));
            J cross = add(mul(hi, rem(b, 65536)), mul(lo, divFloor(b, 65536)));
            create(name, {"a", "b"}, {ret(wrap(add(low, mul(rem(cross, 65536), 65536)), CXType_UInt))});
        }
        return helpers.at(name).call({left, right}, true);
    }
    J bitwise(C c, string code, J left, J right, CXTypeKind result) {
        if (bits(result) > 32 || bits(result) == 0)
            fail(c, "位运算只支持至多 32 位整数");
        string name = code == "&" ? "bits_and" : code == "|" ? "bits_or" : "bits_xor";
        if (!helpers.contains(name)) {
            // A nibble table avoids 32 loop iterations and preserves all low
            // bits without server-side code or a custom extension.
            auto table = p.var(name + "_lut", 256);
            for (int i = 0; i < 16; i++)
                for (int j = 0; j < 16; j++)
                    p.vars[table]["value"][i * 16 + j] = code == "&"   ? (i & j)
                                                         : code == "|" ? (i | j)
                                                                       : (i ^ j);
            string x = p.var(name + "_x"), y = p.var(name + "_y"), r = p.var(name + "_out"),
                   place = p.var(name + "_place");
            J index = add(add(mul(rem(getv(x), 16), 16), rem(getv(y), 16)), 1);
            Code step = {setv(r, add(getv(r), mul(getv(place), item(table, index)))),
                         setv(x, divFloor(getv(x), 16)), setv(y, divFloor(getv(y), 16)),
                         setv(place, mul(getv(place), 16))};
            create(name, {"a", "b"},
                   {setv(x, wrap(arg("a"), CXType_UInt)), setv(y, wrap(arg("b"), CXType_UInt)),
                    setv(r, 0), setv(place, 1),
                    VirtualDisk::loopUntil(cmp("EQ", add(getv(x), getv(y)), 0), step), ret(getv(r))});
        }
        return wrap(helpers.at(name).call({left, right}, true), result);
    }
    J shift(C c, string code, J left, J count, CXTypeKind result) {
        if (bits(result) > 32 || !bits(result))
            fail(c, "移位只支持至多 32 位整数");
        if (count.is_number() && (count < 0 || count >= 32))
            fail(c, "32 位移位计数应在 0～31");
        string name = code == "<<" ? "shift_left" : uns(result) ? "shift_logical" : "shift_signed";
        if (!helpers.contains(name)) {
            J a = arg("a"), n = arg("n");
            J power = op("POWER", 2, n);
            // Discard all shifted-out high bits before multiplying.
            J value = code == "<<" ? mul(rem(wrap(a, CXType_UInt), op("POWER", 2, sub(32, n))), power)
                                   : divFloor(a, power);
            // checkedShift has validated the count at the source call site.
            create(name, {"a", "n"}, {ret(value)});
        }
        return wrap(helpers.at(name).call({left, count}, true), result);
    }
    J digits(J input, int radix, bool upper) {
        string name = "format_" + to_string(radix) + (upper ? "_upper" : "_lower");
        if (!helpers.contains(name)) {
            string lut = p.var(name + "_lut", radix);
            string chars = upper ? "0123456789ABCDEF" : "0123456789abcdef";
            for (int i = 0; i < radix; ++i)
                p.vars[lut]["value"][i] = chars.substr(i, 1);
            string n = p.var(name + "_n"), s = p.var(name + "_s");
            Code step = {setv(s, join(item(lut, add(rem(getv(n), radix), 1)), getv(s))),
                         setv(n, divFloor(getv(n), radix))};
            create(name, {"a"},
                   {setv(n, wrap(arg("a"), CXType_UInt)), setv(s, ""),
                    choose(cmp("EQ", getv(n), 0), {ret("0")}),
                    VirtualDisk::loopUntil(cmp("EQ", getv(n), 0), step), ret(getv(s))});
        }
        return helpers.at(name).call({input}, true);
    }
};
