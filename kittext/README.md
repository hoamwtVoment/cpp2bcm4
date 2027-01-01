# KitText 0.1 · 非官方 Kitten 4 文本前端

用 UTF-8 文本编写一个角色的逻辑，输出可编辑的 .bcm4。它与 cpp2bcm4 共享 bcm4.hpp 里的工程写入器，但自己解析源码，不加载 libclang.dll，也不需要 Python、Node 或网页插件。工具本身是 Windows x64 C++ 程序。此语言不是编程猫官方脚本格式。

## 示例

先按[仓库首页](../README.md)构建 kittext 和 check_graph。下表给出本目录中同名 .kit 源码的编译结果，生成后可在 Kitten 4 中打开并点击开始。

| 文件 | 积木数（含影子） | 操作或预期 |
|---|---:|---|
| sum.bcm4 | 20 | 角色说出“总和 = 55” |
| jump.bcm4 | 67 | A/D 或方向键左右移动，空格起跳；停止按钮结束 |
| spiral.bcm4 | 25 | 画 80 段递增的线，每次转 91° |
| logic.bcm4 | 39 | 循环求阶乘，判断通过时显示 OK |

## 写自己的工程

将下列内容以 UTF-8 保存为 hello.kit：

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

在仓库根目录使用 PowerShell，或把一个 .kit 文件拖到 kittext.exe 上。默认输出同目录同名 .bcm4。程序不会覆盖现有文件，修改后请换个输出名。

```powershell
.\build\Release\kittext.exe hello.kit --check
.\build\Release\kittext.exe hello.kit -o hello-01.bcm4
.\build\Release\check_graph.exe hello-01.bcm4 --stdout
.\build\Release\kittext.exe .\kittext\jump.kit -o my-jump.bcm4 --max-blocks 200
.\build\Release\check_graph.exe my-jump.bcm4 --jump-demo
```

--check 只编译并统计，不写文件。默认上限 800 块，--max-blocks 可设为 1 到 15000。超出预算会停止输出；这不是 Kitten 官方性能阈值。源文件最大 256 KiB。错误消息通常给出行、列和原因。--jump-demo 只验证随附跳跃示例的指定轨迹，不是适用于任意游戏的自动评分器。

## 语法速查

- 每个工程只有一个 start { ... }。用 // 注释。赋值和指令以半角分号结尾；花括号块后不加分号。
- 变量：在 start 最外层用 let 声明，可用中文变量名。数字和文本不能混合赋值。使用双引号写文本，支持 JSON 风格转义。
- 运算：+ - * / %、括号、单目负号。除法是积木数值除法，并不是 C++ 整数除法。拼接文本用 join(a,b)。
- 条件：== != < <= > >=、!、&&、||。用 if 条件 { ... } else { ... }，else 可以省略。数字不能直接充当条件。
- 循环：repeat 次数 { ... }、while 条件 { ... }、forever { ... }。运动循环请留出 wait(0.03); 之类的等待，让舞台刷新。
- 输入：key("A") 到 key("Z")、key("Space")、key("Left")、key("Right")、key("Up")、key("Down")。
- 控制：goto(x,y); move(步数); turn(角度); size(百分比); wait(秒数); say(内容);
- 画笔：clear(); penSize(粗细); down(); up();

## 当前边界

这是直接生成积木的文本语言，不是 C++ 兼容层，也不是把任意项目压成少量积木的解释器。尚未实现多角色、广播、函数、列表、库导入和外部图形或网络 API。示例中的移动跳跃是独立的运动模型，没有移植任何游戏客户端。离线检查器只模拟了测试需要的积木，不代替官方编辑器和真实帧率测试。
