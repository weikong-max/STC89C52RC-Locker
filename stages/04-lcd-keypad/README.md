# LCD1602 与 4×4 矩阵键盘独立联测

2026-12-18 23:07:19，STC-ISP V6.97C 在 CH340 本地串口 报告下载成功，12T。见本地下载记录。未独立读回，后续实机测试已反馈正常。

这份程序只测试屏幕、瞬时按键和 RAM 中的计数器。没有柜号、密码、LED 动画或存储逻辑。四路 LED 独立自检已由用户反馈实测正常。联测屏幕和键盘的实物结果需另记。

- [接线及方向](引脚核对.md)　[逐键验收](逐键验收.md)　[硬件配置](src/board.h)
- [Keil 工程](lcd_keypad_test.uvproj)　[联测 HEX](Objects/lcd_keypad_test.hex)　[回退到 LED 自检](rollback/Led4_Diag_12T.hex)
- [原工程及引脚比对](logs/pins.txt)　[Keil 编译](logs/keil.txt)　[实际 HEX 离线测试](logs/hex_execution.txt)

## 现场使用

确认本次下载成功并断电后，再将 STC89C52RC 从锁紧座移到主板 SK1。核对芯片第 1 脚、LCD 第 1 脚、H5 的 1–2 短接和副板九根跳线。勿将 CH340 留在主板 P3.0、P3.1。屏幕背光与字符显示是独立的，只有背光时先调 R8，再断电检查 LCD 插接和 RN1。

上电显示 KEY TEST 和 PRESS A KEY。随后第 1 行保留最后键名，第 2 行是 COUNT 和五位十进制累计数。每个有效键加一，达到 99999 后不再加。断电重启回到欢迎画面，计数归零。无效键仅显示，保持原计数。多键重叠时等待全部松开，避免误计。任一键都不执行存取操作。

## 开发和复验

目标 LCD_KEYPAD_12T，Keil µVision 5 + C51。使用兼容 AT89C52 的 8051 寄存器模板，实物目标 STC89C52RC，外部晶振 11.0592 MHz，12T。定时器 0 模式 2，每 18 次溢出扫描一次，间隔 5 ms。按下及释放各需连续五次稳定采样。LCD 接 8 位总线，每个节拍最多刷新四个字符，每行不超过 16 个。芯片复位后保持 P3.6 和 P3.7 原状态，无 I²C 操作。

在本目录 PowerShell 运行以下命令可复验。第三条的参数可以改成两份原工程所在目录，省略参数只核对包内导出。

```powershell
.\build.ps1
.\tests\run.ps1
py -X utf8 .\tests\check_pins.py "$HOME\Downloads"
```

测试工具用本地 GCC 构建 [emu8051](https://github.com/jarikomppa/emu8051/tree/5dc681275151c4a5d7b85ec9ff4ceb1b25abd5a8)，附 [MIT 许可](tests/emu8051/LICENSE)。它向模拟 P2 输入行列开关状态，按 LCD E 下降沿读取屏幕数据。离线通过不能证明实物屏幕、跳线及接触正常。这些脚本不启动 STC-ISP。

回退文件是上次已实测的 LED 自检。刷回它会替换本联测固件，需恢复原先 LED 自检的接线及限流条件。联测和 LED 自检程序都不读写外部 AT24C02。

