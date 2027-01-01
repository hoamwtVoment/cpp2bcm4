#pragma once
// Virtual, volatile byte storage. No host path ever reaches an OS file API.
// File indexes are resolved at compile time. Handles are allocated at run time.
// Each stream has its own cursor and error/EOF flags, even on a shared file.
struct VirtualDisk {
    static constexpr int capacity = 1024, maxFiles = 16, maxOpen = 8;
    string data, len, exists, file, pos, canRead, canWrite, append, eof, err;
    map<string, int> files;
    Code init, helpers;
    Func reader{"VFS_read"}, writer{"VFS_write"};
    static J plusB(J a, J b) { return op("ADD", a, b); }
    static J minusB(J a, J b) { return op("MINUS", a, b); }
    static J both(J a, J b) { return op("AND", a, b, "logic_operation"); }
    static J either(J a, J b) { return op("OR", a, b, "logic_operation"); }
    static J param(string s) { return block("procedures_2_parameter", {{"param_name", s}}); }
    static J result(J x) {
        return block("procedures_2_return_value", {}, {{"VALUE", x}}, {}, mut(" items=\"1\""));
    }
    static J loopUntil(J cond, Code body) {
        return block("repeat_forever_until", {}, {{"condition", cond}}, {{"DO", body}});
    }
    static bool accepts(string n) {
        static const set<string> list = {"fopen", "remove", "fclose", "fputc",    "fgetc",
                                         "fputs", "fseek",  "ftell",  "rewind",   "feof",
                                         "fread", "fwrite", "ferror", "clearerr", "fflush"};
        return list.contains(n);
    }
    static bool isFile(CXType t) {
        t = clang_getCanonicalType(t);
        return t.kind == CXType_Pointer &&
               str(clang_getTypeSpelling(clang_getPointeeType(t))).find("_KittenFile") != string::npos;
    }
    int path(C x) {
        x = strip(x);
        if (x.kind != CXCursor_StringLiteral)
            fail(x, "虚拟路径必须是字符串字面量");
        auto s = constant(x).get<string>();
        if (s.empty() || s.size() > 100)
            fail(x, "虚拟路径长度为 1～100 字节");
        if (!files.contains(s)) {
            int n = int(files.size()) + 1;
            if (n > maxFiles)
                fail(x, "超过 16 个虚拟文件名");
            files[s] = n;
        }
        return files.at(s);
    }
    void start(Project &p) {
        if (!data.empty())
            return;
        data = p.var("VFS_bytes", 1);
        exists = p.var("VFS_exists", maxFiles);
        len = p.var("VFS_size", maxFiles);
        file = p.var("VFS_file", maxOpen + 1);
        pos = p.var("VFS_pos", maxOpen + 1);
        canRead = p.var("VFS_readable", maxOpen + 1);
        canWrite = p.var("VFS_writable", maxOpen + 1);
        append = p.var("VFS_append", maxOpen + 1);
        eof = p.var("VFS_eof", maxOpen + 1);
        err = p.var("VFS_error", maxOpen + 1);
        for (int i = 1; i <= maxOpen; i++)
            init.push_back(item(file, i, 0));
    }
    void finish(Project &p, Code &globals, Code &defs) {
        if (data.empty())
            return;
        p.vars[data]["value"] = vector<int>(max(size_t(1), files.size()) * capacity, 0);
        vector<string> paths(files.size());
        for (auto &[s, i] : files) {
            paths[i - 1] = s;
            init.push_back(item(exists, i, 0));
            init.push_back(item(len, i, 0));
        }
        if (!paths.empty()) {
            auto id = p.var("VFS_paths", int(paths.size()));
            p.vars[id]["value"] = paths;
        }
        globals.insert(globals.begin(), init.begin(), init.end());
        defs.insert(defs.end(), helpers.begin(), helpers.end());
    }
    J address(J f, J off) { return plusB(op("MULTIPLY", minusB(f, 1), capacity), plusB(off, 1)); }
    void ensureRead(Project &p) {
        if (!reader.params.empty())
            return;
        reader.params = {"fd"};
        J h = param("fd"), f = item(file, h), cursor = item(pos, h);
        string r = p.var("VFS_byte");
        Code success = {setv(r, item(data, address(f, cursor))), item(pos, h, plusB(cursor, 1))};
        Code body = {setv(r, -1),
                     choose(cmp("EQ", item(canRead, h), 1),
                            {choose(cmp("LT", cursor, item(len, f)), success, {item(eof, h, 1)})},
                            {item(err, h, 1)}),
                     result(getv(r))};
        helpers.push_back(reader.define(body));
    }
    void ensureWrite(Project &p) {
        if (!writer.params.empty())
            return;
        writer.params = {"fd", "octet"};
        J h = param("fd"), f = item(file, h), cursor = item(pos, h), size = item(len, f);
        string r = p.var("VFS_written");
        Code success = {
            loopUntil(cmp("GTE", size, cursor),
                      {item(data, address(f, size), 0), item(len, f, plusB(size, 1))}),
            setv(r, block("math_modulo", {},
                          {{"DIVIDEND", plusB(block("math_modulo", {},
                                                    {{"DIVIDEND", param("octet")}, {"DIVISOR", 256}}),
                                              256)},
                           {"DIVISOR", 256}})),
            item(data, address(f, cursor), getv(r)), item(pos, h, plusB(cursor, 1)),
            choose(cmp("GT", cursor, size), {item(len, f, cursor)})};
        Code body = {setv(r, -1), choose(cmp("EQ", item(append, h), 1), {item(pos, h, size)}),
                     choose(both(cmp("EQ", item(canWrite, h), 1), cmp("LT", cursor, capacity)), success,
                            {item(err, h, 1)}),
                     result(getv(r))};
        helpers.push_back(writer.define(body));
    }
    J open(Project &p, C c, const Nodes &a, Code &out) {
        int f = path(a.at(0));
        C m = strip(a.at(1));
        if (m.kind != CXCursor_StringLiteral)
            fail(m, "打开模式必须是字面量");
        string mode = constant(m).get<string>();
        if (mode.empty() || string("rwa").find(mode[0]) == string::npos ||
            !set<string>{"", "+", "b", "b+", "+b"}.contains(mode.substr(1)))
            fail(c, "仅支持 r/w/a 和 +、b");
        bool plus = mode.find('+') != string::npos;
        string index = p.var("VFS_open");
        J h = getv(index);
        out.push_back(setv(index, 1));
        out.push_back(loopUntil(cmp("EQ", item(file, h), 0), {setv(index, plusB(h, 1))}));
        J valid = cmp("LTE", h, maxOpen);
        if (mode[0] == 'r')
            valid = both(valid, cmp("EQ", item(exists, f), 1));
        Code create;
        if (mode[0] == 'w')
            create.push_back(item(len, f, 0));
        create.push_back(item(exists, f, 1));
        create.push_back(item(file, h, f));
        create.push_back(item(pos, h, mode == "a" || mode == "ab" ? item(len, f) : J(0)));
        create.push_back(item(canRead, h, mode[0] == 'r' || plus ? 1 : 0));
        create.push_back(item(canWrite, h, mode[0] != 'r' || plus ? 1 : 0));
        create.push_back(item(append, h, mode[0] == 'a' ? 1 : 0));
        create.push_back(item(eof, h, 0));
        create.push_back(item(err, h, 0));
        out.push_back(choose(valid, create, {setv(index, 0)}));
        return h;
    }
    template <class E> J emit(Project &p, C call, const Nodes &a, Code &out, E expr) {
        start(p);
        string n = name(call);
        if (n == "fopen")
            return open(p, call, a, out);
        string r = p.var("VFS_rc");
        J rv = getv(r);
        out.push_back(setv(r, -1));
        if (n == "remove") {
            int f = path(a.at(0));
            J valid = cmp("EQ", item(exists, f), 1);
            for (int i = 1; i <= maxOpen; i++)
                valid = both(valid, cmp("NEQ", item(file, i), f));
            out.push_back(choose(valid, {item(exists, f, 0), item(len, f, 0), setv(r, 0)}));
            return rv;
        }
        bool second = n == "fputs" || n == "fputc";
        J h = expr(a.at(second ? 1 : 0));
        string handle = p.var("VFS_handle");
        out.push_back(setv(handle, h));
        h = getv(handle);
        J f = item(file, h), cur = item(pos, h);
        Code ok;
        if (n == "fclose")
            ok = {item(file, h, 0), setv(r, 0)};
        else if (n == "ftell")
            ok = {setv(r, cur)};
        else if (n == "fflush")
            ok = {setv(r, 0)};
        else if (n == "feof" || n == "ferror")
            ok = {setv(r, item(n == "feof" ? eof : err, h))};
        else if (n == "rewind" || n == "clearerr") {
            ok = {item(eof, h, 0), item(err, h, 0), setv(r, 0)};
            if (n == "rewind")
                ok.push_back(item(pos, h, 0));
        } else if (n == "fseek") {
            J delta = expr(a.at(1)), base = constant(a.at(2));
            if (base != 0 && base != 1 && base != 2)
                fail(call, "需要 SEEK_SET、SEEK_CUR 或 SEEK_END");
            string off = p.var("VFS_seek");
            J seek = getv(off);
            ok = {setv(off, plusB(base == 0   ? J(0)
                                  : base == 1 ? cur
                                              : item(len, f),
                                  delta)),
                  choose(both(cmp("GTE", seek, 0), cmp("LTE", seek, capacity)),
                         {item(pos, h, seek), item(eof, h, 0), setv(r, 0)})};
        } else if (n == "fgetc") {
            ensureRead(p);
            ok = {setv(r, reader.call({h}, true))};
        } else if (n == "fputc") {
            ensureWrite(p);
            J x = expr(a.at(0));
            ok = {setv(r, writer.call({h, x}, true))};
        } else if (n == "fputs") {
            C text = strip(a.at(0));
            if (text.kind != CXCursor_StringLiteral)
                fail(text, "fputs 目前需要字符串字面量");
            string bytes = constant(text).get<string>();
            if (bytes.size() > capacity)
                fail(text, "虚拟文件单次写入超过 1024 字节");
            ensureWrite(p);
            ok.push_back(setv(r, 0));
            for (unsigned char x : bytes)
                ok.push_back(choose(cmp("NEQ", rv, -1), {setv(r, writer.call({h, int(x)}, true))}));
        } else
            fail(call, "不支持的虚拟文件操作");
        out.push_back(
            choose(both(cmp("GTE", h, 1), cmp("LTE", h, maxOpen)), {choose(cmp("GT", f, 0), ok)}));
        return rv;
    }
};
