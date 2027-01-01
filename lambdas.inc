// Each lambda has one Clang-generated operator() with its own lexical scope.
// A closure stores an address for every reference capture and private storage
// for every value capture. Pass the selected instance's addresses explicitly:
// two copies of a mutable closure must not accidentally share a counter.
struct Capture {
    C decl;
    bool byRef;
    CXType type;
};
struct Lambda {
    C method;
    vector<Capture> fields;
    bool convertible = false;
    bool hasThis = false;
    int thisBytes = 0; // [this] shares a pointer, [*this] copies a POD record.
};
map<unsigned, unsigned> lambdaTypes;
map<unsigned, Lambda> lambdas;
map<unsigned, Code> closures;
map<unsigned, J> captured;
unsigned lambdaType(C obj) {
    auto t = canonicalType(obj);
    if (t.kind == CXType_LValueReference)
        t = clang_getCanonicalType(clang_getPointeeType(t));
    if (t.kind != CXType_Record)
        return 0;
    auto id = key(clang_getTypeDeclaration(t));
    return lambdaTypes.contains(id) ? lambdaTypes.at(id) : 0;
}
// clang_visitChildren does not expose implicit [&] captures. Determine their
// declarations by walking the body and excluding this function's own locals.
void lambdaBody(C c, set<unsigned> &locals, map<unsigned, C> &uses, bool &usesThis) {
    if (c.kind == CXCursor_LambdaExpr)
        fail(c, "暂不支持嵌套 lambda");
    // libclang omits the implicit this in unqualified field/method accesses.
    if (c.kind == CXCursor_CXXThisExpr || (c.kind == CXCursor_MemberRefExpr && kids(c).empty()))
        usesThis = true;
    if (c.kind == CXCursor_UnaryExpr)
        return; // sizeof/alignof: no evaluation or capture of the operand.
    if (c.kind == CXCursor_CXXForRangeStmt) {
        auto v = kids(c);
        if (v.size() != 3 || v[0].kind != CXCursor_VarDecl)
            fail(c, "lambda 内的范围 for 需要一个具名迭代变量");
        // Do not walk the compiler-generated *__begin initializer: the
        // implicit iterator is not a source-level free variable.
        locals.insert(key(v[0]));
        lambdaBody(v[1], locals, uses, usesThis);
        lambdaBody(v[2], locals, uses, usesThis);
        return;
    }
    if (c.kind == CXCursor_VarDecl || c.kind == CXCursor_ParmDecl)
        locals.insert(key(c));
    if (c.kind == CXCursor_DeclRefExpr) {
        auto d = clang_getCursorReferenced(c);
        if (d.kind == CXCursor_ParmDecl ||
            (d.kind == CXCursor_VarDecl && clang_Cursor_hasVarDeclGlobalStorage(d) == 0))
            uses[key(d)] = d;
    }
    for (auto node : kids(c))
        lambdaBody(node, locals, uses, usesThis);
}
void collectLambda(C c, Nodes &flat) {
    if (c.kind != CXCursor_LambdaExpr) {
        for (auto child : kids(c))
            collectLambda(child, flat);
        return;
    }
    auto decl = clang_getTypeDeclaration(canonicalType(c));
    if (lambdaTypes.contains(key(decl)))
        return;
    C method = clang_getNullCursor();
    for (auto m : kids(decl))
        if (m.kind == CXCursor_CXXMethod && name(m) == "operator()")
            method = m;
    if (clang_Cursor_isNull(method))
        fail(c, "需要非泛型 lambda 和完整参数类型");
    auto tu = clang_Cursor_getTranslationUnit(c);
    CXToken *raw = nullptr;
    unsigned count = 0;
    clang_tokenize(tu, clang_getCursorExtent(c), &raw, &count);
    vector<string> cap;
    for (unsigned i = 0; i < count; ++i) {
        if (clang_getTokenKind(raw[i]) == CXToken_Comment)
            continue;
        auto word = str(clang_getTokenSpelling(tu, raw[i]));
        cap.push_back(word);
        if (word == "]")
            break;
    }
    clang_disposeTokens(tu, raw, count);
    if (cap.size() < 2 || cap.front() != "[" || cap.back() != "]")
        fail(c, "无法读取 lambda 捕获列表");
    optional<bool> fallback;
    map<string, bool> byName;
    bool withThis = false, copyThis = false;
    for (size_t i = 1; i + 1 < cap.size();) {
        bool ref = cap[i] == "&";
        if (i == 1 && (ref || cap[i] == "=") && (cap[2] == "," || cap[2] == "]")) {
            fallback = ref;
            ++i;
        } else if (cap[i] == "this" || (cap[i] == "*" && cap[i + 1] == "this")) {
            withThis = true;
            copyThis = cap[i] == "*";
            i += copyThis ? 2 : 1;
        } else {
            if (ref)
                ++i;
            if (i + 1 >= cap.size())
                fail(c, "无法解析 lambda 捕获");
            byName.emplace(cap[i++], ref);
        }
        if (cap[i] == "]")
            break;
        if (cap[i++] != ",")
            fail(c, "暂不支持 lambda 初始化捕获、参数包或宏捕获");
    }
    set<unsigned> own;
    map<unsigned, C> uses;
    lambdaBody(method, own, uses, withThis);
    for (auto child : kids(c))
        if (child.kind == CXCursor_VariableRef)
            uses[ref(child)] = clang_getCursorReferenced(child);
    Lambda lam{method, {}, cap.size() == 2, withThis};
    if (withThis) {
        auto owner = clang_getCursorSemanticParent(decl);
        if (lam.convertible || !instance(owner))
            fail(c, "无法确定 lambda 的外层 this 对象");
        if (copyThis)
            lam.thisBytes = recordSize(c, canonicalType(clang_getCursorSemanticParent(owner)));
    }
    for (auto &[k, d] : uses) {
        if (own.contains(k))
            continue;
        if (!byName.contains(name(d)) && !fallback)
            fail(c, "不能确定 lambda 捕获方式: " + name(d));
        bool ref = byName.contains(name(d)) ? byName.at(name(d)) : *fallback;
        byName.erase(name(d));
        auto t = canonicalType(d);
        if (t.kind == CXType_LValueReference)
            t = clang_getCanonicalType(clang_getPointeeType(t));
        if (t.kind == CXType_Record) {
            // A reference capture shares the original lifetime and must not
            // byte-copy an owning object such as std::string.
            if (!ref)
                recordSize(c, t);
        } else if (t.kind == CXType_ConstantArray) {
            auto bytes = clang_Type_getSizeOf(t);
            if (bytes < 1 || bytes > 16384 || !clang_isPODType(t))
                fail(c, "lambda 数组捕获仅支持 1～16384 字节的定长普通数据");
        } else
            Memory::width(c, t);
        mem.taken.insert(k);
        if (t.kind == CXType_ConstantArray)
            mem.arrays = true;
        lam.fields.push_back({d, ref, t});
    }
    if (!byName.empty())
        fail(c, "未解析的 lambda 捕获: " + byName.begin()->first);
    lambdaTypes[key(decl)] = key(method);
    lambdas.emplace(key(method), std::move(lam));
    flat.push_back(method);
}
Code closureAddresses(C src, unsigned method, Code &out, bool copying = false) {
    auto obj = strip(src);
    auto &lam = lambdas.at(method);
    if (obj.kind == CXCursor_CallExpr && clang_getCursorReferenced(obj).kind == CXCursor_Constructor) {
        auto a = args(obj);
        if (a.size() != 1)
            fail(obj, "无法复制 lambda 闭包");
        obj = strip(a.front());
    }
    if (lambdaType(obj) != method)
        fail(obj, "lambda 类型不匹配");
    Code original;
    if (obj.kind == CXCursor_DeclRefExpr && closures.contains(ref(obj))) {
        original = closures.at(ref(obj));
        if (!copying)
            return original;
    } else if (obj.kind != CXCursor_LambdaExpr)
        fail(obj, "需要 lambda 字面量或具名闭包");
    Code slots;
    if (lam.hasThis) {
        auto objAddr = original.empty() ? self(src) : original.front();
        if (lam.thisBytes) {
            auto dst = allocateLocal(src, lam.thisBytes);
            out.push_back(mem.routine("memmove").call({dst, objAddr, lam.thisBytes}, false));
            objAddr = dst;
        }
        slots.push_back(capture(out, objAddr));
    }
    for (size_t i = 0; i < lam.fields.size(); ++i) {
        auto &[d, byRef, t] = lam.fields[i];
        if (original.empty() && !mem.addresses.contains(key(d)))
            fail(src, "无法获取 lambda 捕获地址: " + name(d));
        J addr = original.empty() ? mem.addresses.at(key(d)) : original.at(i + lam.hasThis);
        if (byRef) {
            slots.push_back(capture(out, addr));
        } else {
            auto dst = allocateLocal(src, int(clang_Type_getSizeOf(t)));
            if (t.kind == CXType_Record || t.kind == CXType_ConstantArray)
                out.push_back(mem.routine("memmove").call({dst, addr, clang_Type_getSizeOf(t)}, false));
            else {
                auto width = Memory::width(src, t);
                out.push_back(mem.store(dst, width, mem.load(addr, width)));
            }
            slots.push_back(dst);
        }
    }
    return slots;
}
J lambdaPointer(C c, unsigned method, Code &out) {
    if (!lambdas.at(method).convertible || !tokens.contains(method))
        fail(c, "只有无捕获 lambda 可以转换为函数指针");
    closureAddresses(c, method, out);
    return tokens.at(method);
}
J lambdaToken(C c, C conversion, Code &out) {
    auto owner = key(clang_getCursorSemanticParent(conversion));
    if (!lambdaTypes.contains(owner))
        fail(c, "不支持用户定义转换函数");
    auto parts = kids(c);
    if (parts.size() != 1 || kids(parts.front()).size() != 1)
        fail(c, "无法定位 lambda 转换对象");
    return lambdaPointer(kids(parts.front()).front(), lambdaTypes.at(owner), out);
}
