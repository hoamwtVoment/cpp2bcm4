// Function designators are opaque integer tokens outside the RAM range.
// A typed Kitten procedure dispatches only to compatible definitions.
// No host address or platform callback is ever used.
map<unsigned, int> tokens;
set<unsigned> referencedFunctions;
map<unsigned, C> libraryTargets;
vector<pair<unsigned, CXType>> indirectEdges;
vector<pair<CXType, Func>> routers;
Code routerDefs;
static CXType signature(CXType t) {
    t = clang_getCanonicalType(t);
    if (t.kind == CXType_Pointer)
        t = clang_getCanonicalType(clang_getPointeeType(t));
    return t;
}
static bool functionType(CXType t) {
    return t.kind == CXType_FunctionProto || t.kind == CXType_FunctionNoProto;
}
optional<CXType> indirect(C c) {
    if (c.kind != CXCursor_CallExpr)
        return {};
    auto d = clang_getCursorReferenced(c);
    if (d.kind == CXCursor_Constructor || d.kind == CXCursor_ConversionFunction)
        return {};
    auto nodes = kids(c);
    if (nodes.empty())
        return {};
    // libclang attaches the declaration of make to BOTH calls in make()(x).
    // Only an actual function designator (not the result of another call)
    // can skip evaluating the callee and bind directly to that declaration.
    C designator = strip(nodes.front());
    if ((d.kind == CXCursor_FunctionDecl || d.kind == CXCursor_CXXMethod) &&
        (designator.kind == CXCursor_DeclRefExpr || designator.kind == CXCursor_MemberRefExpr) &&
        ref(designator) == key(d))
        return {};
    auto t = signature(canonicalType(nodes.front()));
    if (!functionType(t))
        return {};
    if (t.kind != CXType_FunctionProto || clang_isFunctionTypeVariadic(t))
        fail(c, "间接调用需要完整且非变参的函数原型");
    return t;
}
static bool compatible(CXType a, CXType b) {
    a = signature(a);
    b = signature(b);
    if (clang_equalTypes(a, b))
        return true;
    if (a.kind != CXType_FunctionProto || b.kind != CXType_FunctionProto ||
        clang_getFunctionTypeCallingConv(a) != clang_getFunctionTypeCallingConv(b) ||
        clang_isFunctionTypeVariadic(a) != clang_isFunctionTypeVariadic(b) ||
        !clang_equalTypes(clang_getResultType(a), clang_getResultType(b)))
        return false;
    int count = clang_getNumArgTypes(a);
    if (count != clang_getNumArgTypes(b))
        return false;
    for (int i = 0; i < count; ++i)
        if (!clang_equalTypes(clang_getUnqualifiedType(clang_getArgType(a, i)),
                              clang_getUnqualifiedType(clang_getArgType(b, i))))
            return false;
    return true;
}
void inspectCallback(C c) {
    if (c.kind == CXCursor_DeclRefExpr && functionType(canonicalType(c))) {
        referencedFunctions.insert(ref(c));
        auto d = clang_getCursorReferenced(c);
        if (d.kind == CXCursor_FunctionDecl &&
            clang_Location_isInSystemHeader(clang_getCursorLocation(d)) &&
            clang_Cursor_isNull(clang_getCursorDefinition(d)))
            libraryTargets[ref(c)] = d;
    }
    auto t = indirect(c);
    if (!t)
        return;
    indirectEdges.emplace_back(current, *t);
    auto actual = args(c);
    if (int(actual.size()) != clang_getNumArgTypes(*t))
        fail(c, "间接调用参数数量不匹配");
    for (unsigned i = 0; i < actual.size(); ++i)
        if (clang_getCanonicalType(clang_getArgType(*t, i)).kind == CXType_LValueReference)
            markLvalue(actual[i]);
}
void linkCallbacks() {
    // Expose the same target implementations to direct and indirect calls.
    // Only include builtins whose parameters can all be supplied at runtime.
    for (auto &[k, decl] : libraryTargets) {
        if (funcs.contains(k))
            continue;
        string n = name(decl);
        if (!Memory::builtin(n) && !mathBuiltin(n))
            continue;
        tokens[k] = 65536 + int(tokens.size());
        definitions[k] = decl;
    }
    erase_if(tokens, [&](const auto &pair) { return !referencedFunctions.contains(pair.first); });
    // Conservatively include every compatible target before computing recursion.
    for (auto &[caller, sig] : indirectEdges)
        for (auto &[k, tag] : tokens)
            if (compatible(sig, canonicalType(definitions.at(k))))
                deps[caller].insert(k);
}
J functionToken(C c) {
    auto fn = clang_getCursorReferenced(c);
    if (mem.addresses.contains(key(fn)) && type(fn) == CXType_LValueReference)
        return mem.addresses.at(key(fn));
    if (!tokens.contains(key(fn)))
        fail(c, "函数地址需要工程内定义的普通函数或静态成员函数");
    return tokens.at(key(fn));
}
Func router(CXType sig) {
    for (auto &[t, f] : routers)
        if (compatible(t, sig))
            return f;
    Func f{"__bcm_dispatch_" + to_string(routers.size() + 1)};
    f.params = {"callee", "location"};
    Code values, body;
    auto ret = clang_getCanonicalType(clang_getResultType(sig));
    int n = clang_getNumArgTypes(sig) + (ret.kind == CXType_Record);
    for (int i = 0; i < n; ++i) {
        string arg = "value" + to_string(i);
        f.params.push_back(arg);
        values.push_back(Memory::arg(arg));
    }
    auto id = Memory::arg("callee");
    for (auto &[k, tag] : tokens) {
        if (!compatible(sig, canonicalType(definitions.at(k))))
            continue;
        Code branch;
        bool returns = ret.kind != CXType_Void;
        J call;
        if (funcs.contains(k)) {
            call = funcs.at(k).call(values, returns);
        } else {
            string n = name(definitions.at(k));
            if (mathBuiltin(n)) {
                if (checkUB && n == "abs")
                    branch.push_back(choose(cmp("EQ", values.at(0), -2147483648LL),
                                            halt(join(Memory::arg("location"), " abs 结果溢出"))));
                call = mathCall(n, values);
            } else {
                if (checkUB && (n == "free" || n == "realloc")) {
                    auto ptr = values.at(0);
                    auto valid = mem.routine("valid_heap").call({ptr, 0, 1}, true);
                    branch.push_back(
                        choose(VirtualDisk::both(cmp("NEQ", ptr, 0), cmp("EQ", valid, 0)),
                               halt(join(Memory::arg("location"), " 释放地址无效或重复释放"))));
                }
                call = mem.routine(n).call(values, returns);
            }
        }
        if (returns)
            branch.push_back(Memory::ret(call));
        else {
            branch.push_back(call);
            branch.push_back(Memory::ret(0));
        }
        body.push_back(choose(cmp("EQ", id, tag), branch));
    }
    body.push_back(choose(cmp("EQ", id, 0), halt(join(Memory::arg("location"), " 空函数指针调用")),
                          halt(join(Memory::arg("location"), " 无效函数指针或签名不匹配"))));
    body.push_back(Memory::ret(0));
    routerDefs.push_back(f.define(body));
    routers.emplace_back(sig, f);
    return f;
}
J invokeIndirect(C c, CXType sig, Code &out, bool asExpr) {
    auto result = clang_getCanonicalType(clang_getResultType(sig));
    auto actual = args(c);
    C callee = kids(c).front();
    J token = capture(out, expr(callee, out));
    Code values = {token, join("UB ", site(c))};
    J destination;
    if (result.kind == CXType_Record) {
        destination = allocateLocal(c, recordSize(c, result));
        values.push_back(destination);
    }
    for (unsigned i = 0; i < actual.size(); i++) {
        auto t = clang_getCanonicalType(clang_getArgType(sig, i));
        values.push_back(argument(actual[i], t, out, actual.size() > 1));
    }
    auto f = router(sig);
    if (!destination.is_null()) {
        out.push_back(f.call(values, false));
        return destination;
    }
    if (asExpr && result.kind == CXType_Void)
        fail(c, "void 回调不能用作数值");
    return f.call(values, asExpr);
}
J argument(C a, CXType t, Code &out, bool snapshot) {
    if (t.kind == CXType_LValueReference)
        return capture(out, bindRef(a, t, out));
    if (t.kind == CXType_Record) {
        auto slot = allocateLocal(a, recordSize(a, t));
        auto src = recordSource(a, out);
        recordCopy(a, t, slot, src, out);
        return slot;
    }
    auto value = pointer(a) ? pointerExpr(a, out) : expr(a, out);
    return snapshot ? capture(out, value) : value;
}
// Follow references in concrete bodies to a fixed point. Never lower a
// dependent template pattern, or guess a specialization from its name.
void linkImplementations(Nodes &flat) {
    set<unsigned> linked;
    for (C c : flat)
        if ((c.kind == CXCursor_FunctionDecl || c.kind == CXCursor_CXXMethod ||
             c.kind == CXCursor_Constructor || c.kind == CXCursor_Destructor) &&
            clang_isCursorDefinition(c))
            linked.insert(key(c));
    auto linkSpecial = [&](C site, C fn) {
        if (clang_CXXMethod_isDefaulted(fn))
            return;
        auto def = clang_getCursorDefinition(fn);
        if (clang_Cursor_isNull(def))
            fail(site, "缺少构造或析构函数定义");
        if (linked.insert(key(def)).second)
            flat.push_back(def);
    };
    for (size_t i = 0; i < flat.size(); ++i) {
        collectLambda(flat[i], flat);
        Nodes pending{flat[i]};
        while (!pending.empty()) {
            C c = pending.back();
            pending.pop_back();
            if (c.kind == CXCursor_StaticAssert || c.kind == CXCursor_UnaryExpr)
                continue;
            if (c.kind == CXCursor_VarDecl && type(c) == CXType_Record && !lambdaType(c)) {
                auto dt = destructorOf(canonicalType(c));
                if (!clang_Cursor_isNull(dt))
                    linkSpecial(c, dt);
            }
            if (c.kind == CXCursor_DeclRefExpr || c.kind == CXCursor_CallExpr ||
                c.kind == CXCursor_MemberRefExpr) {
                C fn = clang_getCursorReferenced(c);
                if (fn.kind == CXCursor_Constructor && !lambdaType(c))
                    linkSpecial(c, fn);
                if (fn.kind == CXCursor_FunctionDecl || fn.kind == CXCursor_CXXMethod) {
                    bool special = !clang_Cursor_isNull(clang_getSpecializedCursorTemplate(fn));
                    bool library = clang_Location_isInSystemHeader(clang_getCursorLocation(fn));
                    auto def = clang_getCursorDefinition(fn);
                    if (special && !library && clang_Cursor_isNull(def))
                        fail(c, "找不到模板实例的定义");
                    if ((library || special) && !clang_Cursor_isNull(def) &&
                        !lambdas.contains(key(def)) && linked.insert(key(def)).second)
                        flat.push_back(def);
                }
            }
            auto parts = kids(c);
            pending.insert(pending.end(), parts.begin(), parts.end());
        }
    }
}
