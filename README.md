# cpp2bcm4

把一小段 C、C++ 或 KitText 文本编译成编程猫 Kitten 4 的 `.bcm4` 工程。生成的是可以继续编辑的原生积木、变量和自定义过程，不需要浏览器插件。

**项目已停止开发，以源码快照留存。** 适合研究积木生成和小型程序，不适合移植完整游戏或桌面应用。这是非官方实验项目，与编程猫无隶属关系。

## 先选一个入口

| 工具 | 输入 | 适合做什么 |
|---|---|---|
| `kittext` | [KitText 脚本](kittext/README.md) | 直接写角色动作、键盘输入、画笔和循环。无需 LLVM。 |
| `cpp2bcm4` | [单个 C / C++ 源文件](examples/) | 观察函数、数组、指针和部分 C++ 语义如何转换成积木。依赖 libclang。 |
| `check_graph` | 生成的工程 | 离线检查积木连接、过程绑定及部分运行结果。不是官方引擎。 |
| `make_suite` | 已编译的 C / C++ 示例 | 将示例组合成分卷自测工程。 |

如果只想看效果，先试 [sum.kit](kittext/sum.kit)。它生成 **20 块积木**，点击开始后角色会说出 `总和 = 55`。

```text
start {
    let 总和 = 0;
    let i = 1;
    repeat 10 {
        总和 = 总和 + i;
        i = i + 1;
    }
    say(join("总和 = ", 总和));
}
```

## 在 Windows 上构建

仓库只提供源码。使用 Windows x64、Visual Studio 2022 的「使用 C++ 的桌面开发」组件、Windows SDK 和 CMake 3.20 或更高版本。以下 PowerShell 命令从仓库根目录运行。

### 路线 A：只编译 KitText 和检查器

```powershell
cmake -S . -B build -G "Visual Studio 17 2022" -A x64
cmake --build build --config Release --target kittext check_graph
.\build\Release\kittext.exe .\kittext\sum.kit -o .\sum-demo.bcm4
.\build\Release\check_graph.exe .\sum-demo.bcm4 --stdout
```

在 Kitten 4 中通过「文件 → 打开电脑文件」选择 `sum-demo.bcm4`，然后点击「开始」。输出文件已存在时请换一个新文件名。

### 路线 B：构建 C / C++ 转换器

另需 LLVM 22 的开发文件。确认安装目录包含 `include/clang-c/Index.h`、`lib/libclang.lib` 和 `bin/libclang.dll`。按实际安装位置修改 `LLVM_ROOT`。

```powershell
cmake -S . -B build -G "Visual Studio 17 2022" -A x64 "-DLLVM_ROOT=C:/Program Files/LLVM"
cmake --build build --config Release --parallel 4
.\build\Release\cpp2bcm4.exe .\examples\twice.cpp -o .\twice-demo.bcm4
.\build\Release\check_graph.exe .\twice-demo.bcm4 --stdout
```

[twice.cpp](examples/twice.cpp) 的预期输出是 `30`。移动编译器时须一并保留同目录下的 `libclang.dll` 和 `include/`。用 `--check` 只检查不写文件，或用 `--check-ub` 插入部分运行时错误检查；后者会增加积木数量。

## 为什么不适合大型工程

代码会展开成积木。一次合并 54 个示例产生了 **14,286 块积木、931 个变量和列表，文件约 8.9 MB**。浏览器版 Kitten 4 打开时出现过页面无响应，桌面版也出现明显卡顿。能生成文件、通过离线检查，不等于编辑器能流畅打开或运行。

- 优先编译单个小示例。KitText 默认预算为 800 块，可用 `--max-blocks` 调整；写入器上限为 15,000 块。这些是工具内部限制，不是官方性能保证。
- C17 / C++17 是解析模式，不是完整兼容承诺。仅支持单个翻译单元，没有通用链接器、完整 STL、异常、线程或系统图形与网络接口。
- 虚拟堆只有 4 KiB，静态区 16 KiB。虚拟文件存放在作品列表里，重新开始会重置，不能访问宿主磁盘。

详见 [语言、标准库与运行时边界](docs/compatibility.md)。

## 测试与分卷

完整构建后可运行离线回归。可选的 `NATIVE_TESTS` 会编译并运行固定清单中的参考程序，将其标准输出与积木解释器的结果比较。仅对已审核的测试源码启用。

```powershell
cmake -S . -B build -DNATIVE_TESTS=ON
cmake --build build --config Release --parallel 4
ctest --test-dir build -C Release -j 4 --output-on-failure
```

留存版本在 Windows x64 上的最后一次完整离线回归为 **323/323**。测试包括编译、错误诊断、原生输出对照、积木图回读和 KitText 示例，不是 C++ 标准一致性认证。

跑完测试后，使用下面的命令把生成的示例分成独立的小工程。目标目录必须尚不存在。

```powershell
.\build\Release\make_suite.exe --split .\build .\pages
.\build\Release\check_graph.exe --pages .\pages
```

优先打开 `pages/page-01.bcm4`。本版 54 项分成 33 页，第一页 336 块，最大一页 1,411 块。每页独立运行，`INDEX.txt` 列出各页内容。不要把其他工程直接放进用于合并的 `build/` 根目录。

## 源码索引

- [compiler.hpp](compiler.hpp)：Clang AST 到积木的转换；[memory.hpp](memory.hpp)、[vfs.hpp](vfs.hpp) 实现虚拟内存与文件。
- [kittext/main.cpp](kittext/main.cpp)：KitText 解析与生成；[bcm4.hpp](bcm4.hpp) 是两个前端共用的工程写入器。
- [tests/check.cpp](tests/check.cpp)：离线检查器；[suite.cpp](suite.cpp) 和 [catalog.hpp](catalog.hpp) 负责自测生成与用例目录。

第三方组件：[nlohmann/json](LICENSE-json.txt) 和 [LLVM / libclang](LICENSE-LLVM.txt)。对应许可文件只适用于各自的组件。
