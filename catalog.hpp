#pragma once
#include <string>
#include <vector>
namespace board {
struct Row {
    std::string source, label, expected;
};
inline constexpr int pageLimit = 6;
inline constexpr int firstPageCount = 4;
inline constexpr int pageTarget = 850;
inline constexpr int pageCeiling = 1500;
inline constexpr int pageStatusX = 861;
inline constexpr int pageY(int index) { return 198 + index * 78; }
inline const std::vector<Row> catalog = {{"spiral", "画笔与转向", "80/80"},
                           {"twice", "函数与循环", "30"},
                           {"multi", "多参数函数", "42"},
                           {"calc", "输入与输出", "结果 = 42"},
                           {"array", "数组与取模", "even sum = 20\n"},
                           {"loop", "循环控制", "sum = 25\n"},
                           {"logic", "短路与余数", "-2,-1,4,1"},
                           {"args", "参数副本", "7,1,15"},
                           {"recursive", "递归与栈", "21,5040"},
                           {"mutual", "相互递归", "1,0"},
                           {"matrix", "二维数组", "21"},
                           {"alias", "指针别名", "1252,-37"},
                           {"records", "结构体", "13,-8,5,10"},
                           {"memory", "字节操作", "305441656,4,0"},
                           {"heap", "动态分配", "heap sum = 360"},
                           {"fragment", "空间回收", "1"},
                           {"strings", "字符串长度", "4,2"},
                           {"text", "文本处理", "Hello:World:e:1"},
                           {"files", "文件读写", "sum = 55"},
                           {"seek", "文件定位", "65,66,90"},
                           {"binary_io", "二进制读写", "4/4:-300,200000,77,9"},
                           {"vfs_edges", "文件边界", "1"},
                           {"bitword", "位运算与进制", "135790DF/eca86420/337"},
                           {"wrap", "整数回绕", "4294967295,0,5,65535,-1,3"},
                           {"shift", "移位运算", "1,80,2147483648,-11"},
                           {"switch", "分支与贯穿", "132,5"},
                           {"select", "条件初始化", "40,2"},
                           {"partial", "省略循环项", "17,10"},
                           {"early", "提前返回", "exit 3"},
                           {"static", "静态变量", "126"},
                           {"refs", "引用与别名", "16,9,26"},
                           {"overload", "重载与默认参数", "25,12,21,4"},
                           {"methods", "成员函数", "50,7,14"},
                           {"byvalue", "结构体传值", "4,4,9,4"},
                           {"copy", "对象复制", "10,20,11,25"},
                           {"refarray", "数组引用递归", "4,5,9"},
                           {"range", "范围循环", "54,10,3"},
                           {"lifetime", "引用与临时量", "42,3,7"},
                           {"dispatch", "函数指针表", "24,29,25,1"},
                           {"callback", "引用回调", "17,1"},
                           {"indirect", "间接递归", "33,30"},
                           {"sortfind", "记录排序与查找", "-8,7,9,2,1"},
                           {"algorithms", "头文件与比较器", "9,7,-2,1,23"},
                           {"fnreturn", "回调返回对象", "9,22"},
                           {"closure", "闭包复制与捕获", "3,4,3,28,2"},
                           {"chars", "字符分类与转换", "A7 Z3!:2,10,1"},
                           {"templates", "函数模板与特化", "9,5,12,12"},
                           {"box", "类模板与下标", "7,11,-2,16"},
                           {"stdarray", "定长容器与迭代", "4,4,14,17"},
                           {"stdalgo", "排序、查找与求和", "-2,8,3,23"},
                           {"ctor", "构造与初始化顺序", "123,10,21"},
                           {"guards", "跳转与逆序析构", "32475,324751"},
                           {"ctor_types", "模板与全局对象", "C5,C8,4,11,10,15,D8,D5"},
                           {"strclass", "动态字符串深拷贝", "cat!,Bat,4"}};
} // namespace board
