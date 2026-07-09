# SSH Guardian 批处理脚本使用说明

这些 `.bat` 文件用于答辩现场双击运行，避免手动输入 PowerShell 命令。

## 推荐答辩顺序

1. 双击 `01_start_demo.bat`
2. 双击 `02_open_dashboard.bat`
3. 在 SSH 客户端中连接 `127.0.0.1:2222`，用户 `tester@dev`，密码 `client-demo`
4. 演示命令：
   - `echo hello`
   - `sudo id`
   - `rm -rf /`
5. 如需自动化验证，先关闭演示环境，或双击 `00_stop_demo_processes.bat`，再双击 `03_run_e2e_test.bat`
6. 如需现场 1000 并发测试，先关闭演示环境，或双击 `00_stop_demo_processes.bat`，再双击 `04_run_capacity_1000.bat`
7. 如需检查进程和端口，双击 `05_check_status.bat`

## 注意事项

- `01_start_demo.bat` 运行后窗口不要关闭。
- 1000 并发测试前不要同时运行演示环境，否则端口可能被占用。
- 1000 并发测试通常需要数分钟。
- 成功结果以 `"result": "PASS"` 和 `exit code: 0` 为准。
