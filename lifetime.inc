// Object lifetime lowering. A pending action is emitted on each path leaving
// its lexical scope; compiling an early exit must not pop the fallthrough path.
Code cleanups, atExit;
J initializerObject;
size_t breakMark = 0, continueMark = 0;
void unwind(size_t mark, Code &out) {
    for (size_t i = cleanups.size(); i > mark; --i)
        out.push_back(cleanups[i - 1]);
}
void closeScope(size_t mark, Code &out) {
    if (mark == cleanups.size())
        return;
    if (skip.empty())
        unwind(mark, out);
    else {
        // continue has already run the actions of the constructed prefix.
        Code normal;
        unwind(mark, normal);
        out.push_back(choose(cmp("EQ", getv(skip), 0), normal));
    }
    cleanups.resize(mark);
}
void scoped(C stmt, Code &out) {
    auto mark = cleanups.size();
    statement(stmt, out);
    closeScope(mark, out);
}
static C destructorOf(CXType t) {
    if (t.kind == CXType_Record && !clang_isPODType(t)) {
        for (C member : kids(clang_getTypeDeclaration(t)))
            if (member.kind == CXCursor_Destructor && !clang_CXXMethod_isDefaulted(member))
                return member;
    }
    return clang_getNullCursor();
}
void scheduleDestructor(C var, CXType t, J base) {
    auto dt = destructorOf(t);
    if (clang_Cursor_isNull(dt))
        return;
    if (current && clang_Cursor_getStorageClass(var) == CX_SC_Static)
        fail(var, "暂不支持需要析构的静态局部对象");
    if (!funcs.contains(key(dt)))
        fail(var, "无法绑定析构函数");
    (current ? cleanups : atExit).push_back(funcs.at(key(dt)).call({base}, false));
}
static C memberDefault(C field) {
    if (type(field) != CXType_ConstantArray)
        for (auto part : kids(field))
            if (clang_isExpression(part.kind))
                return part;
    return clang_getNullCursor();
}
// A user-written constructor does not by itself make the compiler-generated
// copy operations nontrivial. We can copy a flat object's representation
// only after Clang has selected a defaulted operation and every field is POD.
static void flatLayout(C at, CXType t) {
    auto owner = clang_getTypeDeclaration(t);
    auto pattern = clang_getSpecializedCursorTemplate(owner);
    if (owner.kind == CXCursor_UnionDecl)
        fail(at, "不支持非平凡联合体");
    for (C m : kids(clang_Cursor_isNull(pattern) ? owner : pattern)) {
        if (m.kind == CXCursor_CXXBaseSpecifier ||
            ((m.kind == CXCursor_CXXMethod || m.kind == CXCursor_Destructor) && clang_CXXMethod_isVirtual(m)))
            fail(at, "不支持继承或虚函数");
        if (!clang_Cursor_isNull(pattern) && m.kind == CXCursor_Destructor && !clang_CXXMethod_isDefaulted(m))
            fail(at, "暂不支持带自定义析构的类模板");
    }
    for (auto field : recordFields(t))
        if (!clang_isPODType(canonicalType(field)) || clang_Cursor_isBitField(field))
            fail(field, "暂不支持引用成员、位域或嵌套非平凡对象");
}
void initMembers(C fn, Code &body) {
    auto owner = clang_getCursorSemanticParent(fn);
    auto t = canonicalType(owner);
    if (owner.kind == CXCursor_UnionDecl)
        fail(fn, "不支持联合体构造");
    map<unsigned, C> initializers;
    auto parts = kids(fn);
    for (size_t i = 0; i + 1 < parts.size(); ++i) {
        C part = parts[i];
        if (part.kind == CXCursor_MemberRef) {
            auto member = clang_getCursorReferenced(part);
            auto value = parts.at(++i);
            if (member.kind != CXCursor_FieldDecl || !clang_isExpression(value.kind))
                fail(part, "无法解析成员初始化表达式");
            initializers[key(member)] = value;
        } else if (clang_isExpression(part.kind))
            fail(part, "暂不支持委托构造或基类初始化");
    }
    // The text order of a mem-initializer-list is not the execution order.
    for (C field : recordFields(t)) {
        auto k = key(field);
        auto init = initializers.contains(k) ? initializers.at(k) : memberDefault(field);
        initializers.erase(k);
        auto offset = clang_Cursor_getOffsetOfField(field);
        if (offset < 0 || offset % 8 || clang_Cursor_isBitField(field))
            fail(field, "不支持位域成员初始化");
        auto ft = canonicalType(field);
        if (ft.kind == CXType_LValueReference || ft.kind == CXType_RValueReference ||
            !clang_isPODType(ft))
            fail(field, "暂不支持引用成员或嵌套非平凡对象");
        if (!clang_Cursor_isNull(init))
            initObject(field, ft, op("ADD", self(fn), offset / 8), init, body);
    }
    if (!initializers.empty())
        fail(fn, "未能匹配成员初始化列表");
}
bool construct(C origin, CXType t, J base, C init, Code &out) {
    if (clang_Cursor_isNull(init))
        return false;
    C call = strip(init);
    if (call.kind == CXCursor_CXXFunctionalCastExpr) {
        auto parts = kids(call);
        if (!parts.empty())
            call = strip(parts.back());
    }
    if (call.kind != CXCursor_CallExpr)
        return false;
    auto fn = clang_getCursorReferenced(call);
    if (fn.kind != CXCursor_Constructor)
        return false;
    if (!sameObjectType(call, t))
        fail(origin, "不支持跨类型的构造目标");
    if (!funcs.contains(key(fn))) {
        if (!clang_isPODType(t) && clang_CXXMethod_isDefaulted(fn) &&
            (clang_CXXConstructor_isCopyConstructor(fn) || clang_CXXConstructor_isMoveConstructor(fn))) {
            auto src = recordSource(args(call).at(0), out);
            out.push_back(mem.routine("memmove").call({base, src, clang_Type_getSizeOf(t)}, false));
            return true;
        }
        return false;
    }
    auto formal = args(fn), actual = args(call);
    if (actual.size() != formal.size())
        fail(call, "构造参数数量不匹配");
    Code values{base};
    for (size_t i = 0; i < actual.size(); ++i) {
        C a = missingArgument(actual[i]) ? defaultArgument(call, fn, i) : actual[i];
        values.push_back(argument(a, canonicalType(formal[i]), out, true));
    }
    out.push_back(funcs.at(key(fn)).call(values, false));
    return true;
}
