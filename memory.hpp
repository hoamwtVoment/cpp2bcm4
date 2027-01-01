#pragma once
// Kitten lists are 1-based. Address 0 is NULL; a byte at address N lives in
// slot N. All addressable integer objects share this one little-endian image.
struct Memory {
    static constexpr int heapBytes = 4096, first = 16, limit = first + heapBytes;
    int next = limit;
    Project &p;
    string ram, tags, ascii;
    Code init, functions;
    map<unsigned, J> addresses;
    set<unsigned> taken;
    bool arrays = false;
    bool checked = false;
    string requested;
    map<int, Func> loads, stores;
    map<string, Func> runtime;
    explicit Memory(Project &project) : p(project) {}
    static J arg(string s) { return VirtualDisk::param(s); }
    static J ret(J v) { return VirtualDisk::result(v); }
    static J add(J a, J b) { return op("ADD", a, b); }
    static J sub(J a, J b) { return op("MINUS", a, b); }
    static J mul(J a, J b) { return op("MULTIPLY", a, b); }
    static J round(J a, bool up = false) {
        return block("math_round", {{"OP", up ? "ROUNDUP" : "ROUNDDOWN"}}, {{"NUM", a}});
    }
    static J mod(J a, J b) { return block("math_modulo", {}, {{"DIVIDEND", a}, {"DIVISOR", b}}); }
    static J byte(J v) { return mod(add(mod(v, 256), 256), 256); }
    static J until(J done, Code body) { return VirtualDisk::loopUntil(done, body); }
    static bool builtin(string n) {
        static const set<string> ops = {"malloc",  "free",    "calloc",  "realloc", "memset",
                                        "memcpy",  "memmove", "memcmp",  "strlen",  "strcmp",
                                        "strncmp", "strcpy",  "strncpy", "strcat",  "strchr"};
        return ops.contains(n);
    }
    void enable() {
        if (ram.empty())
            ram = p.var("RAM", 1);
    }
    J charAt(J x) {
        if (ascii.empty()) {
            ascii = p.var("ASCII", 256);
            for (int i = 0; i < 256; ++i)
                p.vars[ascii]["value"][i] = ((i >= 32 && i <= 126) || i == 9 || i == 10 || i == 13)
                                                ? string(1, char(i))
                                                : string("[byte ") + to_string(i) + "]";
        }
        return item(ascii, add(byte(x), 1));
    }
    int reserve(C origin, int bytes) {
        enable();
        int pos = (next + 15) & ~15;
        if (bytes <= 0 || bytes > 16384 || pos + bytes > limit + 16384)
            fail(origin, "虚拟静态区超出 16 KiB");
        next = pos + bytes;
        return pos;
    }
    void finish(Code &globals, Code &defs) {
        if (ram.empty())
            return;
        p.vars.at(ram)["value"] = vector<int>(next, 0);
        globals.insert(globals.begin(), init.begin(), init.end());
        defs.insert(defs.end(), functions.begin(), functions.end());
    }
    // Positive width denotes a signed integer; a negative width an unsigned value.
    static int width(C at, CXType t) {
        t = clang_getCanonicalType(t);
        switch (t.kind) {
        case CXType_Bool:
        case CXType_UChar:
        case CXType_UShort:
        case CXType_UInt:
        case CXType_ULong:
        case CXType_Pointer:
            return -int(clang_Type_getSizeOf(t));
        case CXType_Char_S:
        case CXType_SChar:
        case CXType_Short:
        case CXType_Int:
        case CXType_Long:
            return int(clang_Type_getSizeOf(t));
        default:
            fail(at, "不能在字节内存中读写 " + str(clang_getTypeSpelling(t)));
        }
    }
    J load(J address, int w) {
        enable();
        if (w == -1)
            return item(ram, address);
        if (!loads.contains(w)) {
            Func fn{string("RAM_read_") + (w < 0 ? "u" : "i") + to_string(abs(w) * 8)};
            fn.params = {"addr"};
            auto a = arg("addr");
            string r = p.var("RAM_val");
            Code body = {setv(r, item(ram, add(a, abs(w) - 1)))};
            if (w > 0)
                body.push_back(choose(cmp("GTE", getv(r), 128), {setv(r, sub(getv(r), 256))}));
            for (int i = abs(w) - 2; i >= 0; --i)
                body.push_back(setv(r, add(mul(getv(r), 256), item(ram, add(a, i)))));
            body.push_back(ret(getv(r)));
            functions.push_back(fn.define(body));
            loads[w] = fn;
        }
        return loads.at(w).call({address}, true);
    }
    J store(J address, int w, J val) {
        enable();
        int n = abs(w);
        if (n == 1)
            return item(ram, address, byte(val));
        if (!stores.contains(n)) {
            Func fn{"RAM_write_" + to_string(n * 8)};
            fn.params = {"addr", "val"};
            string r = p.var("RAM_word");
            Code body = {setv(r, arg("val"))};
            for (int i = 0; i < n; i++) {
                body.push_back(item(ram, add(arg("addr"), i), byte(getv(r))));
                if (i + 1 < n)
                    body.push_back(setv(r, round(op("DIVIDE", getv(r), 256))));
            }
            functions.push_back(fn.define(body));
            stores[n] = fn;
        }
        return stores.at(n).call({address, val}, false);
    }
    J literal(C c, string s) {
        int a = reserve(c, int(s.size() + 1));
        for (int i = 0; i < int(s.size()); ++i)
            init.push_back(item(ram, a + i, int((unsigned char)s[i])));
        init.push_back(item(ram, a + int(s.size()), 0));
        return a;
    }
    void heap() {
        if (!tags.empty())
            return;
        // Boundary tags in units of 16 bytes: positive = live, negative = free.
        // Splitting on allocation and lazy coalescing while searching preserve adjacency.
        tags = p.var("heap_chunks", heapBytes / 16 + 1);
        if (checked)
            requested = p.var("heap_requested", heapBytes / 16);
        init.push_back(item(tags, 1, -heapBytes / 16));
        init.push_back(item(tags, heapBytes / 16 + 1, 0));
    }
    Func routine(string n) {
        if (runtime.contains(n))
            return runtime.at(n);
        enable();
        Func f{"C_" + n};
        Code body;
        J a = arg("a"), b = arg("b"), c = arg("c");
        auto local = [&](string s) { return p.var(n + "_" + s); };
        if (n == "valid_heap") {
            heap();
            f.params = {"a", "b", "c"};
            auto cursor = local("slot"), span = local("span");
            auto k = getv(cursor), len = getv(span), begin = mul(k, 16);
            auto end = add(begin, item(requested, k));
            J valid = VirtualDisk::both(cmp("GTE", a, begin), cmp("LTE", add(a, b), end));
            Code probe = {setv(span, item(tags, k)), choose(cmp("EQ", len, 0), {ret(0)}),
                          choose(cmp("GT", len, 0),
                                 {choose(cmp("EQ", c, 1), {choose(cmp("EQ", begin, a), {ret(1)})},
                                         {choose(valid, {ret(1)})}),
                                  setv(cursor, add(k, len))},
                                 {setv(cursor, sub(k, len))})};
            body = {setv(cursor, 1), until(cmp("GT", k, heapBytes / 16), probe), ret(0)};
        } else if (n == "malloc") {
            heap();
            f.params = {"a"};
            string count = local("need"), slot = local("slot"), span = local("span");
            J k = getv(slot), need = getv(count), len = getv(span), nextTag = item(tags, add(k, len));
            J rounded = round(op("DIVIDE", a, 16), true);
            Code found = {choose(cmp("GT", len, need), {item(tags, add(k, need), sub(need, len))}),
                          item(tags, k, need), ret(mul(k, 16))};
            if (checked)
                found.insert(found.begin(), item(requested, k, a));
            Code freeRegion = {setv(span, sub(0, getv(span))),
                               until(cmp("GTE", nextTag, 0), {setv(span, sub(len, nextTag))}),
                               item(tags, k, sub(0, len)), choose(cmp("GTE", len, need), found)};
            body = {choose(VirtualDisk::either(cmp("LTE", a, 0), cmp("GT", a, heapBytes)), {ret(0)}),
                    setv(count, rounded), setv(slot, 1),
                    until(cmp("GT", k, heapBytes / 16),
                          {setv(span, item(tags, k)), choose(cmp("LT", len, 0), freeRegion),
                           setv(slot, add(k, len))}),
                    ret(0)};
        } else if (n == "free") {
            heap();
            f.params = {"a"};
            J k = op("DIVIDE", a, 16);
            body = {choose(cmp("NEQ", a, 0), {item(tags, k, sub(0, item(tags, k)))})};
        } else if (n == "calloc") {
            f.params = {"a", "b"};
            string r = local("ptr");
            body = {
                setv(r, routine("malloc").call({mul(a, b)}, true)),
                choose(cmp("NEQ", getv(r), 0), {routine("memset").call({getv(r), 0, mul(a, b)}, false)}),
                ret(getv(r))};
        } else if (n == "realloc") {
            heap();
            f.params = {"a", "b"};
            string size = local("bytes"), r = local("ptr");
            Func release = routine("free"), alloc = routine("malloc"), copy = routine("memcpy");
            Code fits = {ret(a)};
            if (checked)
                fits.insert(fits.begin(), item(requested, op("DIVIDE", a, 16), b));
            body = {choose(cmp("EQ", a, 0), {ret(alloc.call({b}, true))}),
                    choose(cmp("EQ", b, 0), {release.call({a}, false), ret(0)}),
                    setv(size, mul(item(tags, op("DIVIDE", a, 16)), 16)),
                    choose(VirtualDisk::both(cmp("GT", b, 0), cmp("LTE", b, getv(size))), fits),
                    setv(r, alloc.call({b}, true)),
                    choose(cmp("NEQ", getv(r), 0),
                           {copy.call({getv(r), a, getv(size)}, false), release.call({a}, false)}),
                    ret(getv(r))};
        } else if (n == "display") {
            f.params = {"a"};
            string i = local("pos"), display = local("text");
            J val = item(ram, getv(i));
            body = {setv(i, a), setv(display, ""),
                    until(cmp("EQ", val, 0),
                          {setv(display, join(getv(display), charAt(val))), setv(i, add(getv(i), 1))}),
                    ret(getv(display))};
        } else if (n == "strchr") {
            f.params = {"a", "b"};
            string pos = local("pos");
            J val = item(ram, getv(pos));
            body = {setv(pos, a),
                    until(cmp("EQ", val, byte(b)),
                          {choose(cmp("EQ", val, 0), {ret(0)}), setv(pos, add(getv(pos), 1))}),
                    ret(getv(pos))};
        } else if (n == "strcmp" || n == "strncmp") {
            f.params = {"a", "b"};
            string i = local("offset");
            J idx = getv(i), x = item(ram, add(a, idx)), y = item(ram, add(b, idx));
            Code step = {choose(cmp("NEQ", x, y), {ret(sub(x, y))}), choose(cmp("EQ", x, 0), {ret(0)}),
                         setv(i, add(idx, 1))};
            if (n == "strncmp")
                f.params.push_back("c");
            body = {setv(i, 0), until(n == "strncmp" ? cmp("GTE", idx, c) : cmp("NEQ", 0, 0), step),
                    ret(0)};
        } else if (n == "strcpy" || n == "strcat" || n == "strncpy") {
            f.params = {"a", "b"};
            string i = local("offset"), dst = local("dst");
            J idx = getv(i), x = item(ram, add(b, idx));
            body = {setv(i, 0),
                    setv(dst, n == "strcat" ? add(a, routine("strlen").call({a}, true)) : a)};
            if (n == "strncpy") {
                f.params.push_back("c");
                body.push_back(until(cmp("GTE", idx, c),
                                     {choose(cmp("EQ", x, 0), {block("break")}),
                                      item(ram, add(getv(dst), idx), x), setv(i, add(idx, 1))}));
                body.push_back(until(cmp("GTE", idx, c),
                                     {item(ram, add(getv(dst), idx), 0), setv(i, add(idx, 1))}));
            } else {
                body.push_back(
                    until(cmp("EQ", x, 0), {item(ram, add(getv(dst), idx), x), setv(i, add(idx, 1))}));
                body.push_back(item(ram, add(getv(dst), idx), 0));
            }
            body.push_back(ret(a));
        } else if (n == "strlen") {
            f.params = {"a"};
            string i = local("i");
            body = {setv(i, 0),
                    until(cmp("EQ", item(ram, add(a, getv(i))), 0), {setv(i, add(getv(i), 1))}),
                    ret(getv(i))};
        } else {
            f.params = {"a", "b", "c"};
            string i = local("i");
            J idx = getv(i), dst = add(a, idx), src = add(b, idx);
            J action = n == "memset" ? item(ram, dst, byte(b)) : item(ram, dst, item(ram, src));
            if (n == "memcmp") {
                J d = sub(item(ram, dst), item(ram, src));
                action = choose(cmp("NEQ", d, 0), {ret(d)});
            }
            Code forward = {setv(i, 0), until(cmp("GTE", idx, c), {action, setv(i, add(idx, 1))})};
            if (n == "memmove") {
                Code backward = {setv(i, c), until(cmp("LTE", idx, 0), {setv(i, sub(idx, 1)), action})};
                body = {choose(cmp("GT", a, b), backward, forward)};
            } else
                body = forward;
            body.push_back(ret(n == "memcmp" ? J(0) : a));
        }
        functions.push_back(f.define(body));
        runtime.emplace(n, f);
        return f;
    }
};
