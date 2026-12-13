# CoachTicketDesk 使用指南

v6 购票时逐人填写姓名和票种。点 Review booking 后最多保留座位 5 分钟，点 Issue tickets 才会签发模拟车票。只模拟记账，应用不会收款，也不会要求卡号。可在订单里查看 Boarding passes 或导出 PDF。Check-in 按班次和票号检票，Activity 记录事件。停班改签时选择替代方案，核对并勾选差额后点 Record & reissue。

v5 首次启动可创建本地管理员，或在下方选择 Manager 并点击 Open practice desk 临时体验。普通模式只导入初始时刻表。练习模式的操作不会写入车站数据。旅客账号仅能操作本人订单。以下 v4 场景请从 Sell tickets 选择次日，管理订单使用 Bookings，报表使用 Reports。

本项目用 C++17、Qt 6 Widgets 和 CMake 实现。界面采用英文，示例使用虚构的苏格兰班次和英镑票价。所有操作都在本机完成，不连接车站系统，也不收取或退回真实款项。

## 运行

- **macOS** 完整解压 ZIP，打开 CoachTicketDesk.app。v6.0.1 修复了 Cocoa 插件被标记为隐藏时的启动闪退。升级时先退出旧版，再替换应用即可，原账号和订单继续保留。若提示缺少界面插件，请从完整的压缩包重新解压。应用采用临时签名，未经 Apple 公证。若系统拒绝运行，可按下方命令从源码构建。
- **Windows x64** 先完整解压 ZIP，再运行 CoachTicketDesk.exe。请将 DLL 和 platforms 等子目录留在原位。打包脚本同时检查 Qt 和 MSVC 的运行库。
- **从源码编译** 见 [README](../README.md)。本机若保留了开发时的项目内 Qt 工具，可在项目根目录运行以下命令。新克隆的仓库不含该工具目录，需把 QT_ROOT 指向已安装的 Qt 6 桌面套件。

```sh
export QT_ROOT="$PWD/build-tools/qt/6.8.3/macos"
cmake -S . -B build -DCMAKE_PREFIX_PATH="$QT_ROOT" -DCMAKE_BUILD_TYPE=Release
cmake --build build --parallel
ctest --test-dir build --output-on-failure
open build/CoachTicketDesk.app
```

## 体验主要流程

以下场景以首次运行时的示例库为准。操作会立即保存。要看不修改本地数据的演示，可以打开 [55 秒演示视频](demo.mp4)。

1. **联程购票**。在 Find a journey 保留 Edinburgh 到 Aberdeen 和默认日期，选择两人，点 Search，再按 Lowest price 排序。选择 T14 和 N25 的联程，在 Dundee 换乘。两个标签页可分别查看座位。输入姓名后点 Confirm booking。示例总价为 £36。
2. **凭证与退票**。在 My bookings 输入购票时的完整姓名。发车前能保存 PDF，或选择 Refund booking 退掉整笔订单。联程单的两个座位区间会一起释放。
3. **候补转正**。首次运行时次日的 X42 已满，Sam 正在候补。在 Overview 选 X42，把容量预览改为 5。预览显示一人转正、全程余票归零。确认后可在 My bookings 查 Sam。另一种测试方式是在初始数据中退掉 Alex 的订单。
4. **增开班次**。在 Stations 创建站点，在 Routes 创建线路。首站的时间和票价均为 0。之后各站填从首站算起的到达分钟数、离开分钟数和累计便士。打开 Services，点击 Add service，选择这条线路、日期、发车时间和容量。同一车次号可以在不同日期复用。
5. **核对库存**。在 Services 选择 All dates，可查已发车班次。Booked 代表最拥挤路段的已售座位数。Overview 能按日期查看各段实际载客量、全程可用座位和候补需求。Export CSV 可导出当天汇总，不含姓名。
6. **停班改签**。在 Services 中选中未来班次 X20 的表格行，点击 Cancel service。确认影响后，All bookings 会列出受影响的订单。点 Find alternatives，比较新时刻、座位和团体总价后确认。也可直接退款。已开始的联程受到保护。确认停班后不能恢复该班次。

## 数据与边界

- 首次运行将样例解析为前一天、当天和未来七天的固定班次。再次启动不会重置数据。样例日期过后，可在 Services 增开新班次。
- Overview 底部显示当前账号的运行数据目录。退出应用后再复制整个 data 文件夹做备份。主文件为 desk.json，previous.json 是上一次有效快照。CSV 是派生视图，修改它不会改变订单。
- 主文件损坏时，如果存在有效的上一份快照，程序会询问是否恢复，并保留损坏的原件。恢复可能丢失最近一次修改。v4 能读取旧版数据，首次写入会升级格式。不要再用较早版本打开升级后的同一数据目录。
- 按本机民用时间判断发车，精确到分钟。最短换乘 20 分钟，最长 180 分钟。每单 1 至 8 人，每辆车 1 至 80 座。每段必须有连续可用的同一座位。同行偏好尽力满足，最终以座位图为准。
- v5 为乘客、售票员和管理员提供不同的入口与命令权限。运行文件仍受操作系统账号控制，适用于可信的单机环境。请使用模拟姓名。
- 本仓库包含 AI 辅助生成的实现和测试记录。用于课程前请核实 GUI、Qt 和 AI 使用许可，并据实填写团队分工和使用声明。
