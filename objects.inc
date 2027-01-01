// Part of Compiler. An lvalue reference carries a RAM address, not a copy of
// its target. A by-value record instead gets a separate caller-owned slot.
map<unsigned, C> definitions;
static CXType resultType(C fn) {
    return clang_getCanonicalType(clang_getCursorResultType(fn));
}
static bool instance(C fn) {
    return (fn.kind == CXCursor_CXXMethod && !clang_CXXMethod_isStatic(fn)) ||
           fn.kind == CXCursor_Constructor || fn.kind == CXCursor_Destructor;
}
bool refCall(C c) {
    if (auto sig = indirect(c))
        return clang_getCanonicalType(clang_getResultType(*sig)).kind == CXType_LValueReference;
    return c.kind == CXCursor_CallExpr &&
           resultType(clang_getCursorReferenced(c)).kind == CXType_LValueReference;
}
// Implicit class specializations do not enumerate fields via visitChildren.
// visitFields gives the concrete types and ABI offsets, including array bounds.
static Nodes recordFields(CXType t) {
    Nodes fields;
    clang_Type_visitFields(clang_getCanonicalType(t), [](C f, CXClientData data) {
        static_cast<Nodes *>(data)->push_back(f);
        return CXVisit_Continue;
    }, &fields);
    return fields;
}
// Only the bundled std::array has known begin/end semantics. A user class
// with one array field may have custom iterators or side effects.
static optional<CXType> arrayStorage(CXType t) {
    t = clang_getCanonicalType(t);
    if (t.kind != CXType_Record)
        return {};
    C pattern = clang_getSpecializedCursorTemplate(clang_getTypeDeclaration(t));
    if (pattern.kind != CXCursor_ClassTemplate || name(pattern) != "array" ||
        name(clang_getCursorSemanticParent(pattern)) != "std" ||
        !clang_Location_isInSystemHeader(clang_getCursorLocation(pattern)))
        return {};
    auto fields = recordFields(t);
    if (fields.size() != 1 || name(fields.front()) != "__elements" ||
        type(fields.front()) != CXType_ConstantArray || clang_Cursor_getOffsetOfField(fields.front()) != 0)
        return {};
    return canonicalType(fields.front());
}
static bool copyAssignment(C c) {
    if (c.kind != CXCursor_CallExpr)
        return false;
    auto fn = clang_getCursorReferenced(c);
    return fn.kind == CXCursor_CXXMethod &&
           (clang_CXXMethod_isCopyAssignmentOperator(fn) || clang_CXXMethod_isMoveAssignmentOperator(fn));
}
static int recordSize(C c, CXType t) {
    t = clang_getCanonicalType(t);
    auto n = clang_Type_getSizeOf(t);
    if (t.kind != CXType_Record || !clang_isPODType(t) || n < 1 || n > 16384)
        fail(c, "只能按值复制 1～16384 字节的普通数据记录");
    return int(n);
}
void markLvalue(C node) {
    if (clang_Cursor_isNull(node))
        return;
    C a = strip(node);
    if (a.kind == CXCursor_DeclRefExpr)
        mem.taken.insert(ref(a));
    if (a.kind == CXCursor_ArraySubscriptExpr)
        mem.arrays = true;
    if (a.kind == CXCursor_ConditionalOperator) {
        auto v = kids(a);
        markLvalue(v.at(1));
        markLvalue(v.at(2));
    }
}
void scanReferences(C c) {
    if (c.kind == CXCursor_CXXForRangeStmt)
        mem.arrays = true;
    if (c.kind == CXCursor_VarDecl && type(c) == CXType_LValueReference && !lambdaType(c))
        markLvalue(clang_Cursor_getVarDeclInitializer(c));
    if (c.kind == CXCursor_ReturnStmt && definitions.contains(current) &&
        resultType(definitions.at(current)).kind == CXType_LValueReference) {
        auto v = kids(c);
        if (!v.empty())
            markLvalue(v.front());
    }
    if (c.kind != CXCursor_CallExpr || indirect(c))
        return;
    C fn = clang_getCursorReferenced(c);
    // Clang models a closure copy as a constructor taking const lambda&.
    // There is no addressable closure object: closureAddresses copies the
    // captures individually and preserves reference bindings.
    if (fn.kind == CXCursor_Constructor && lambdaType(c))
        return;
    if (fn.kind != CXCursor_FunctionDecl && fn.kind != CXCursor_CXXMethod && fn.kind != CXCursor_Constructor)
        return;
    if (clang_Location_isInSystemHeader(clang_getCursorLocation(fn)) &&
        clang_Cursor_isNull(clang_getCursorDefinition(fn)))
        return;
    auto ps = args(fn), actual = args(c);
    if (instance(fn) && actual.size() == ps.size() + 1)
        actual.erase(actual.begin());
    if (actual.size() != ps.size())
        return;
    for (size_t i = 0; i < ps.size(); ++i) {
        auto a = actual[i];
        if (missingArgument(a)) {
            a = defaultArgument(c, fn, i);
            scanAddresses(a);
        }
        if (type(ps[i]) == CXType_LValueReference) {
            markLvalue(a);
        }
    }
}
static bool missingArgument(C a) {
    return a.kind == CXCursor_UnexposedExpr && kids(a).empty() &&
           clang_equalLocations(clang_getCursorLocation(a), clang_getNullLocation());
}
C defaultArgument(C c, C fn, size_t i) {
    for (C d : {fn, clang_getCanonicalCursor(fn), clang_getCursorDefinition(fn)}) {
        if (clang_Cursor_isNull(d) || int(i) >= clang_Cursor_getNumArguments(d))
            continue;
        auto parts = kids(clang_Cursor_getArgument(d, unsigned(i)));
        if (!parts.empty() && clang_isExpression(parts.back().kind))
            return parts.back();
    }
    fail(c, "未找到第 " + to_string(i + 1) + " 个参数的默认表达式");
}
J self(C c) {
    if (!initializerObject.is_null())
        return initializerObject;
    if (!definitions.contains(current) || !instance(definitions.at(current)) ||
        (lambdas.contains(current) && !lambdas.at(current).hasThis))
        fail(c, "缺少成员函数对象");
    return Memory::arg("this");
}
bool sameObjectType(C a, CXType t) {
    return clang_equalTypes(clang_getUnqualifiedType(canonicalType(a)), clang_getUnqualifiedType(t));
}
bool stableLvalue(C a, CXType t) {
    auto obj = strip(a);
    if (!sameObjectType(obj, t))
        return false;
    if (obj.kind == CXCursor_ConditionalOperator) {
        auto v = kids(obj);
        return stableLvalue(v.at(1), t) && stableLvalue(v.at(2), t);
    }
    return obj.kind == CXCursor_DeclRefExpr || obj.kind == CXCursor_MemberRefExpr ||
           obj.kind == CXCursor_ArraySubscriptExpr || refCall(obj) ||
           (obj.kind == CXCursor_UnaryOperator && unary(obj) == CXUnaryOperator_Deref);
}
J bindRef(C a, CXType t, Code &out) {
    t = clang_getCanonicalType(clang_getPointeeType(t));
    C obj = strip(a);
    if (t.kind == CXType_Record)
        return recordSource(a, out);
    if (stableLvalue(a, t))
        return address(obj, out);
    if (!clang_isConstQualifiedType(t))
        fail(a, "无法获取引用目标的稳定地址");
    // Materialise a converted scalar or a prvalue exactly once.
    int w = Memory::width(a, t);
    auto temp = allocateLocal(a, abs(w));
    auto val = t.kind == CXType_Pointer ? pointerExpr(a, out) : expr(a, out);
    out.push_back(mem.store(temp, w, val));
    return temp;
}
void recordCopy(C c, CXType t, J dst, J src, Code &out) {
    int n = recordSize(c, t);
    out.push_back(mem.routine("memmove").call({dst, src, n}, false));
}
J assignRecord(C c, Code &out) {
    if (c.kind == CXCursor_CallExpr && funcs.contains(ref(c)))
        return invoke(c, out, true);
    auto a = c.kind == CXCursor_CallExpr ? args(c) : kids(c);
    if (a.size() != 2)
        fail(c, "记录赋值需要两个操作数");
    auto src = capture(out, recordSource(a[1], out));
    auto dst = capture(out, address(a[0], out));
    auto t = canonicalType(a[0]);
    if (!clang_isPODType(t) && c.kind == CXCursor_CallExpr &&
        clang_CXXMethod_isDefaulted(clang_getCursorReferenced(c))) {
        flatLayout(c, t);
        out.push_back(mem.routine("memmove").call({dst, src, clang_Type_getSizeOf(t)}, false));
    } else
        recordCopy(c, t, dst, src, out);
    return dst;
}
J recordSource(C src, Code &out) {
    auto c = strip(src);
    auto t = canonicalType(c);
    // Accessing fields and passing a reference never copies the receiver.
    if (!clang_isPODType(t) && c.kind != CXCursor_CallExpr &&
        c.kind != CXCursor_InitListExpr && stableLvalue(c, t))
        return address(c, out);
    if (c.kind == CXCursor_CallExpr) {
        C fn = clang_getCursorReferenced(c);
        if (refCall(c) && (indirect(c) || funcs.contains(ref(c))))
            return invoke(c, out, true);
        recordSize(c, t);
        if (fn.kind == CXCursor_Constructor) {
            auto a = args(c);
            if (a.size() != 1 || (!clang_CXXConstructor_isCopyConstructor(fn) &&
                                  !clang_CXXConstructor_isMoveConstructor(fn)))
                fail(c, "只支持普通数据记录的隐式复制或移动构造");
            return recordSource(a.front(), out);
        }
        if (copyAssignment(c))
            return assignRecord(c, out);
        if (indirect(c) || funcs.contains(ref(c)))
            return invoke(c, out, true);
        fail(c, "没有记录返回值实现");
    }
    if (c.kind == CXCursor_BinaryOperator && binary(c) == "=")
        return assignRecord(c, out);
    if (c.kind == CXCursor_InitListExpr) {
        int n = recordSize(c, t);
        auto base = allocateLocal(c, n);
        out.push_back(mem.routine("memset").call({base, 0, n}, false));
        initObject(c, t, base, c, out);
        return base;
    }
    return address(c, out);
}
static bool standardString(CXType t) {
    if (t.kind != CXType_Record)
        return false;
    auto decl = clang_getTypeDeclaration(t);
    return name(decl) == "string" && name(clang_getCursorSemanticParent(decl)) == "std" &&
           clang_Location_isInSystemHeader(clang_getCursorLocation(decl));
}
// Read the target header's pointer and length once, using actual field offsets.
pair<J, J> stringSpan(C src, Code &out) {
    auto fields = recordFields(canonicalType(src));
    if (fields.size() != 3 || name(fields[0]) != "buf" || name(fields[1]) != "used")
        fail(src, "std::string 目标头文件与编译器不匹配");
    auto obj = capture(out, recordSource(src, out));
    auto read = [&](C m) {
        return capture(out, mem.load(op("ADD", obj, clang_Cursor_getOffsetOfField(m) / 8),
                                     Memory::width(m, canonicalType(m))));
    };
    return {read(fields[0]), read(fields[1])};
}
// libclang exposes the declarator, the range and the body, not a usable
// declaration of its hidden __begin variable. Address the array directly.
J rangeHeader(C c, const Nodes &v, Code &out, Code &step, Code &body) {
    if (v.size() != 3 || v[0].kind != CXCursor_VarDecl)
        fail(c, "范围 for 需要定长数组或 std::array");
    auto var = v[0];
    auto k = key(var);
    auto arr = canonicalType(v[1]);
    auto storage = arrayStorage(arr);
    if (storage)
        arr = *storage;
    CXType elem;
    J base, n;
    if (standardString(arr)) {
        tie(base, n) = stringSpan(v[1], out);
        elem = clang_getCanonicalType(clang_getPointeeType(canonicalType(recordFields(arr)[0])));
    } else {
        if (arr.kind != CXType_ConstantArray)
            fail(c, "范围 for 需要定长数组、std::array 或 std::string");
        elem = clang_getCanonicalType(clang_getArrayElementType(arr));
        auto count = clang_getArraySize(arr), width = clang_Type_getSizeOf(elem);
        if (count < 1 || width < 1 || width > 16384 || count > 16384 / width)
            fail(c, "范围 for 数组大小超出虚拟内存");
        n = count;
        base = capture(out, storage ? recordSource(v[1], out) : address(v[1], out));
    }
    auto bytes = clang_Type_getSizeOf(elem);
    auto i = tmp();
    out.push_back(setv(i, 0));
    J slot = op("ADD", base, op("MULTIPLY", getv(i), bytes));
    auto t = canonicalType(var);
    if (t.kind == CXType_LValueReference || t.kind == CXType_RValueReference) {
        auto target = clang_getPointeeType(t);
        if (!clang_equalTypes(clang_getUnqualifiedType(elem), clang_getUnqualifiedType(target)))
            fail(var, "范围 for 的引用必须指向原数组元素类型");
        mem.addresses[k] = slot;
    } else if (t.kind == CXType_Record) {
        if (!clang_equalTypes(clang_getUnqualifiedType(elem), clang_getUnqualifiedType(t)))
            fail(var, "范围 for 不支持用户定义转换");
        auto dst = allocateLocal(var, recordSize(var, t));
        mem.addresses[k] = dst;
        recordCopy(var, t, dst, slot, body);
    } else {
        if (t.kind != elem.kind && (!Integers::bits(t.kind) || !Integers::bits(elem.kind)))
            fail(var, "暂不支持这种范围 for 元素转换");
        auto val = Integers::narrow(mem.load(slot, Memory::width(var, elem)), elem.kind, t.kind);
        if (mem.taken.contains(k)) {
            int w = Memory::width(var, t);
            mem.addresses[k] = allocateLocal(var, abs(w));
            body.push_back(mem.store(mem.addresses[k], w, val));
        } else {
            vars[k] = local(name(var));
            body.push_back(setv(vars[k], val));
        }
    }
    step.push_back(setv(i, op("ADD", getv(i), 1)));
    return cmp("LT", getv(i), n);
}
J invoke(C c, Code &out, bool asExpr) {
    if (auto sig = indirect(c))
        return invokeIndirect(c, *sig, out, asExpr);
    auto k = ref(c);
    C fn = definitions.at(k);
    auto ps = args(fn), actual = args(c);
    C closure = clang_getNullCursor();
    C receiver = clang_getNullCursor();
    if (lambdas.contains(k)) {
        if (actual.size() == ps.size() + 1) {
            closure = actual.front();
            actual.erase(actual.begin());
        } else if (actual.size() == ps.size() && !kids(c).empty() &&
                   kids(c).front().kind == CXCursor_MemberRefExpr && kids(kids(c).front()).size() == 1) {
            closure = kids(kids(c).front()).front(); // f.operator()(args...)
        } else
            fail(c, "请使用闭包对象的直接调用语法");
    } else if (instance(fn) && actual.size() == ps.size() + 1 && name(fn).starts_with("operator")) {
        receiver = actual.front();
        actual.erase(actual.begin());
    }
    if (actual.size() != ps.size())
        fail(c, "不支持这种成员运算符或可变参数调用");
    Code values;
    auto result = resultType(fn);
    J destination;
    if (result.kind == CXType_Record) {
        destination = allocateLocal(c, recordSize(c, result));
        values.push_back(destination);
    }
    if (lambdas.contains(k)) {
        auto capturedArgs = closureAddresses(closure, k, out);
        values.insert(values.end(), capturedArgs.begin(), capturedArgs.end());
    } else if (!clang_Cursor_isNull(receiver)) {
        values.push_back(capture(out, recordSource(receiver, out)));
    } else if (fn.kind == CXCursor_Constructor || fn.kind == CXCursor_Destructor) {
        fail(c, "仅支持具名对象的自动构造和析构");
    } else if (fn.kind == CXCursor_CXXMethod) {
        auto nodes = kids(c);
        if (nodes.empty())
            fail(c, "缺少成员调用对象");
        auto member = strip(nodes.front());
        auto objects = kids(member);
        erase_if(objects, [](C a) { return !clang_isExpression(a.kind); });
        if (instance(fn)) {
            if (member.kind != CXCursor_MemberRefExpr || objects.size() > 1)
                fail(c, "不支持此成员调用语法");
            auto base = objects.empty()       ? self(c)
                        : pointer(objects[0]) ? expr(objects[0], out)
                                              : recordSource(objects[0], out);
            values.push_back(capture(out, base));
        } else if (member.kind == CXCursor_MemberRefExpr && !objects.empty()) {
            fail(c, "请通过类型名调用静态成员函数");
        }
    }
    for (size_t i = 0; i < ps.size(); ++i) {
        auto a = actual[i];
        if (missingArgument(a))
            a = defaultArgument(c, clang_getCursorReferenced(c), i);
        auto t = canonicalType(ps[i]);
        values.push_back(argument(a, t, out, actual.size() > 1));
    }
    if (!destination.is_null()) {
        out.push_back(funcs.at(k).call(values, false));
        return destination;
    }
    return funcs.at(k).call(values, asExpr);
}
void collectDefinitions(C parent, Nodes &flat) {
    for (auto c : kids(parent)) {
        if (clang_Location_isInSystemHeader(clang_getCursorLocation(c)))
            continue;
        if (c.kind == CXCursor_FunctionTemplate || c.kind == CXCursor_ClassTemplate ||
            c.kind == CXCursor_ClassTemplatePartialSpecialization)
            continue; // Emitted from their concrete uses by linkImplementations.
        if (c.kind == CXCursor_Namespace || c.kind == CXCursor_LinkageSpec) {
            collectDefinitions(c, flat);
        } else if (c.kind == CXCursor_StructDecl || c.kind == CXCursor_ClassDecl ||
                   c.kind == CXCursor_UnionDecl) {
            for (auto item : kids(c)) {
                if (item.kind == CXCursor_CXXMethod)
                    flat.push_back(item);
                else if (item.kind == CXCursor_VarDecl && clang_isCursorDefinition(item))
                    fail(item, "暂不支持类内静态数据成员定义");
                else if (item.kind == CXCursor_CXXBaseSpecifier)
                    fail(item, "暂不支持继承");
            }
        } else
            flat.push_back(c);
    }
}
