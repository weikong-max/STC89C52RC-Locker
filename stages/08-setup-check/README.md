# 管理员初始化诊断

[Keil 工程](setup_check.uvproj) · [诊断固件](SetupObj/setup_check.hex) · [仿真记录](logs/check.txt)

排查首次注册时的 Setup stopped。启动检查本身不更新记录。若提示 Set admin PIN，继续完成注册会写入管理区。日常使用请选择对应的运行固件。

- PIN already set 表示已设置管理员 PIN。
- Undo pending 表示有待恢复事务，切换回匹配的日常版处理。
- E0 not blank 或 E8 not blank 表示对应区域已有数据，请保留现场。
- EEPROM error 或 Write failed 时检查供电、总线和写保护。

运行 test.ps1 可离线验证。不要用清空 EEPROM 的办法处理以上提示。
