# STC89C52RC 四柜寄存系统

本仓库按开发顺序整理自本地工程快照。每个阶段对应一次归档提交和一个标签，提交时间是归档时间。各阶段可独立打开，历史说明中的现场状态以本页汇总为准。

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

## 编译和复验

进入所选阶段，在 Keil µVision5 中打开对应 `.uvproj`，选择对应目标并执行 Rebuild。也可按该目录的 `build.ps1` 指定 Keil 路径。归档保存原始源码、工程、HEX 和离线测试记录，省略个人配置、原始串口日志、工具授权信息、照片和 EEPROM 内容。保留随附模拟器的 MIT 许可。归档副本的测试脚本默认从 PATH 查找 GCC，可手动指定编译器。

用 Python 3 在仓库根目录运行 `python verify.py`，可按各工程的 SHA-256 清单核验文件和 HEX 格式。重新编译或测试会更新日志，建议在副本中运行。
