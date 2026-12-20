# STC89C52RC 四柜寄存系统与双队计分器

本仓库按开发顺序整理自本地工程快照。每个阶段对应一次归档提交和一个标签，提交时间是归档时间。各阶段可独立打开，历史说明中的现场状态以本页汇总为准。

## 第 11 阶段 · 矩阵键盘双队计分器

[按键、接线与验收](stages/11-matrix-scoreboard/README.md) · [计分器 HEX](stages/11-matrix-scoreboard/Objects/ScoreMatrix_12T.hex) · [Keil 工程](stages/11-matrix-scoreboard/ScoreMatrix51.uvproj)

矩阵键盘版已通过主板实测。沿用寄存柜的 P2 接线，第一排从左到右为 SW1 左队加一、SW2 右队加一、SW3 撤销、SW4 双方清零。两组四位数码管分别显示比分。可撤销最近 8 次有效操作，包括清零。计分器只在 RAM 中保存比分，不访问 AT24C02。

计分器和寄存柜分别烧录。切换前请查看各自的显示接口说明，特别是数码管限流和 H5 跳线要求。

## 第 10 阶段 · 四柜寄存系统日常版

[SW15 使用与验收](stages/10-back/README.md) · [Keil 5 工程](stages/10-back/locker4_sw15.uvproj) · [接线表](stages/10-back/引脚核对.md) · [板级配置](stages/10-back/src/board.h) · [校验清单](stages/10-back/SHA256SUMS.txt)

| 使用场景 | 选择文件 |
| --- | --- |
| 恢复寄存柜日常运行 | [locker4_sw15.hex](stages/10-back/Objects/locker4_sw15.hex) |
| 撤回返回键功能，保留删除键 | [locker4_sw14.hex](stages/10-back/rollback/locker4_sw14.hex) |
| 仅首次设置管理员，须确认管理区空白 | [enroll_sw15.hex](stages/10-back/SetupObj/enroll_sw15.hex)，配置后换回日常固件 |

STC89C52RC，11.0592 MHz，12T，LCD1602 并口，AT24C02 和四路状态 LED。柜门动作由灯模拟。键盘以电阻朝上、接口朝左为准。

| 第 1 列 | 第 2 列 | 第 3 列 | 第 4 列 |
| --- | --- | --- | --- |
| 0 | 1 | 2 | 3 |
| 4 | 5 | 6 | 7 |
| 8 | 9 | 存 | 取 |
| 确定 | 删除一位 | 返回上一步 | 未使用 |

- 存柜时连续两次输入相同的四位密码，每次都要确认。分配最小空柜。取柜先确认柜号，再确认密码。
- 同类错误连续三次锁定 180 秒。已配置管理员后，可在待机或锁定页长按确定约 3 秒。验证期间倒计时继续。选择已占用的柜并两次确认新密码，保存成功才解除普通锁定。选择 0 可验证旧 PIN 并修改管理 PIN。
- 外部 AT24C02 使用 `C0–DF` 保存柜位，`E0–E7` 保存管理员记录，`E8–EF` 用于事务恢复。数据未加密，切勿上传存储器备份或真实 PIN。回退 MCU 固件不会还原先前密码。
- 换版本时先核对芯片、下载口、实际串口及目标 HEX。断电插拔，用独立下载座和 STC-ISP，仅装载程序 HEX。不要清空外部存储器。早期方案、模块自检和初始化诊断不能替代日常固件。

## 开发记录

| 标签 | 阶段 | 内容与验证范围 |
| --- | --- | --- |
| `stage-01-prototype` | [初版与条件版](stages/01-prototype/README.md) | 两份早期接线和存储方案，保留供追溯。不可直接用于现有柜位。 |
| `stage-02-seg8` | [数码管自检](stages/02-seg8/README.md) | 独立检查段选和位选，实机已反馈正常。 |
| `stage-03-led4` | [四路 LED 自检](stages/03-led4/README.md) | 逐灯验证，实机已通过。 |
| `stage-04-lcd-keypad` | [LCD1602 与矩阵键盘联测](stages/04-lcd-keypad/README.md) | 检查 16 键、消抖和显示，修复接线及焊点后完成测试。 |
| `stage-05-single` | [单柜 RAM 流程](stages/05-single/README.md) | 只试 1 号柜，断电不保留，实机已反馈正常。 |
| `stage-06-four` | [四柜存取与掉电记忆](stages/06-four/README.md) | 最小空柜、LED、四类错误计数与 180 秒锁定。实机基础流程已跑通。 |
| `stage-07-admin` | [管理员验证与改密](stages/07-admin/README.md) | 分开首次注册和日常固件，增加指定柜改密和管理 PIN 轮换。 |
| `stage-08-setup-check` | [管理员初始化诊断](stages/08-setup-check/README.md) | 区分已配置、存储区非空、恢复待处理与总线错误。仅供排查。 |
| `stage-09-delete` | [SW14 删除一位](stages/09-delete/README.md) | 修正尚未提交的数字输入，保留错误计数。 |
| `stage-10-back` | [SW15 返回上一步](stages/10-back/README.md) | 保留 SW14，支持逐级返回。STC-ISP 报告下载成功，主板验收待确认。 |
| `stage-11-matrix-scoreboard` | [矩阵键盘双队计分器](stages/11-matrix-scoreboard/README.md) | 第一排四键控制 LED11、LED00，实机测试通过。 |

## 编译和复验

进入所选阶段，在 Keil µVision5 中打开对应 `.uvproj`，选择对应目标并执行 Rebuild。也可按该目录的 `build.ps1` 指定 Keil 路径。归档保存原始源码、工程、HEX 和离线测试记录，省略个人配置、原始串口日志、工具授权信息、照片和 EEPROM 内容。保留随附模拟器的 MIT 许可。归档副本的测试脚本默认从 PATH 查找 GCC，可手动指定编译器。

用 Python 3 在仓库根目录运行 `python verify.py`，可按各工程的 SHA-256 清单核验文件和 HEX 格式。重新编译或测试会更新日志，建议在副本中运行。

在 PowerShell 7 中复验计分器，需要 Python 3、py 启动器和 GCC。进入 stages/11-matrix-scoreboard 后运行 ./tests/run.ps1。

在仓库根目录用以下命令复验第 10 阶段的寄存柜程序。

```powershell
Set-Location stages/10-back
python tests/check_pins.py
./tests/run.ps1
```

[Keil 记录](stages/10-back/logs/locker4_sw15.txt) 给出 5808 字节代码、0 错误、0 警告。[逻辑测试](stages/10-back/logs/logic.txt) 和 [HEX 仿真](stages/10-back/logs/hex_execution.txt) 覆盖四柜、锁定、管理员改密、模拟断电和按键返回。STC-ISP 已报告日常版下载成功，尚需在主板确认实际表现。
