# TexasHoldem

一个使用 C++17、Win32 API 与 Windows GDI 实现的德州扑克桌面演示程序。项目支持可配置真人/电脑座位、规范的无限注下注与边池结算、程序内绘制的完整 52 张牌面，以及无需训练数据或联网的蒙特卡洛混合 AI。

## 下载与运行

在仓库右侧的 **Releases** 页面下载 `texas_holdem_gui.exe`，然后在 Windows 10/11 上直接运行。程序不依赖外部牌面图片或额外 DLL。

> Windows 可能会对未进行商业代码签名的新发布 EXE 显示 SmartScreen 提示。可在下载后核对 Release 页面提供的 SHA-256 摘要。

## 主要功能

- 支持 2～9 人牌局，可逐个座位设置为真人或电脑，真人座位无需连续。
- 庄家、大小盲注、位置优势与行动顺序均按所选物理座次轮转。
- 多人桌采用死按钮规则，并处理三人转单挑和单挑按钮调整。
- 支持完整的无限注下注：最低加注、任意整数加注、短码全下和加注权重开判断。
- 支持主池、多级边池、未跟注筹码退回、弃牌死钱、平分底池与奇数筹码分配。
- 真人牌使用大尺寸显示；多人真人同桌时使用隐私交接界面。
- 52 张牌面与牌背全部由 GDI 绘制，可通过设置页或 `F2` 审查完整牌面。
- 支持高 DPI 缩放，最小窗口尺寸为 1000×720。
- 蒙特卡洛混合 AI 结合摊牌胜率、底池赔率、对手数量、位置和起手牌等级决策。

## 构建

需要 Windows 环境及支持 C++17 的 MinGW-w64 `g++`。运行：

```bat
build_gui.bat
```

等价命令：

```bat
g++ -std=c++17 -O2 -static -mwindows -municode -Wall -Wextra -Wpedantic ^
    -Wformat=2 -Wformat-security -D_FORTIFY_SOURCE=2 ^
    -Wl,--dynamicbase -Wl,--nxcompat -Wl,--high-entropy-va ^
    gui_main.cpp GuiGame.cpp Card.cpp HandEvaluator.cpp ^
    -lgdi32 -luser32 -lbcrypt -o texas_holdem_gui.exe
```

## 测试

```bat
g++ -std=c++17 -O2 -static -Wall -Wextra -Wpedantic -Wformat=2 ^
    -Wformat-security -D_FORTIFY_SOURCE=2 ^
    GuiGameTests.cpp GuiGame.cpp Card.cpp HandEvaluator.cpp ^
    -lbcrypt -o gui_game_tests.exe
gui_game_tests.exe
```

测试内容包括：

- 穷举全部 2,598,960 种五张牌组合并核对十类牌型标准频数；
- A-2-3-4-5 顺子、葫芦和皇家同花顺等牌型；
- 2/6/9 人随机完整牌局与总筹码守恒；
- 死按钮、三人转单挑、短码大盲和短全下；
- 最低加注、加注权重开、边池、未跟注退回和奇数筹码。

## 规则与安全设计

- 洗牌使用 Windows `BCryptGenRandom` 密码学随机源，并通过拒绝采样消除取模偏差。
- 玩家数限制为 2～9，初始筹码限制为 100～1,000,000。
- 发牌和牌型评估入口验证数组边界、牌数、点数与花色。
- GDI 对象按创建路径配对释放，并检查关键资源创建结果。
- 发布构建启用 Fortify、DEP/NX、ASLR 与 64 位高熵地址标志。
- 程序不联网、不执行外部命令，也不读取外部牌面素材。

详细资料：

- [完整操作说明](README_GUI_CN.md)
- [规则审计记录](RULES_AUDIT_CN.md)
- [技术报告（Markdown）](docs/TECHNICAL_REPORT_CN.md)
- [技术报告（Word）](docs/Texas_Holdem_Technical_Report_CN.docx)

## 项目结构

```text
Card.*                 牌与牌组、密码学安全洗牌
HandEvaluator.*        五至七张牌的最佳牌型评估
GuiGame.*              牌局状态、下注、边池、结算与 AI
gui_main.cpp           Win32 窗口、输入与 GDI 绘制
GuiGameTests.cpp       规则、牌型与筹码守恒测试
docs/                  技术报告及架构图
```

## 许可

本项目采用 [MIT License](LICENSE) 开源。
