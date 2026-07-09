# SSH Guardian

C++20 / libssh 实现的 SSH 跳板代理原型。它终止客户端 SSH，会通过 RPC 校验前端身份、
获取后端密码或私钥，固定后端主机密钥，记录并按正则规则允许、告警或阻止命令，同时
提供本地 C++ Web 管理界面。

> 当前版本用于课程设计和功能验证，不应直接作为生产堡垒机。2026-06-29 已在 Windows
> 11 上通过 1000 个完整 SSH 会话并发测试；一会话一线程的资源成本和 reactor 迁移方案
> 见 [docs/DESIGN.md](docs/DESIGN.md)。

## 构建

依赖：CMake 3.24+、C++20 编译器、vcpkg，以及 `libssh`、`cpp-httplib`、
`nlohmann-json`。

```powershell
cmake -S . -B build -DCMAKE_TOOLCHAIN_FILE="$env:VCPKG_ROOT/scripts/buildsystems/vcpkg.cmake"
cmake --build build --config Release
ctest --test-dir build -C Release --output-on-failure
```

Linux/macOS 使用相同 CMake 项目；把 toolchain 路径改为对应 vcpkg 路径。

## 本地运行

1. 复制 `config/proxy.example.json` 为 `config/proxy.json`。
2. 生成代理主机密钥：

   ```powershell
   ssh-keygen -t ed25519 -N '' -f config/ssh_host_ed25519_key
   ```

3. 把后端主机公钥的 SHA-256 指纹写入 `host_key_sha256`。
4. 启动开发用 RPC：`python tools/mock_credential_rpc.py`。
5. 启动：`build/Release/ssh-guardian.exe config/proxy.json`。
6. 登录：`ssh -p 2222 tester@dev@127.0.0.1`，开发口令为 `client-demo`。
7. 管理页：`http://127.0.0.1:8080/?token=<admin-token>`。新版仪表盘会实时展示
   活动会话、后端目标、任务能力、命令规则，以及 allow/warn/deny 审计事件和统计。

真实后端口令通过环境变量 `GUARDIAN_BACKEND_PASSWORD` 提供给 mock；生产环境不得使用
该 mock，也不得把凭据写入配置文件。

## RPC 契约

`POST /v1/client-auth/verify`：

```json
{"username":"tester","password":"...","client_address":"203.0.113.8"}
```

返回 `{"allowed":true}`。

`POST /v1/credentials/resolve`：

```json
{"credential_ref":"vault:ssh/dev","backend_id":"dev"}
```

返回 password：

```json
{"type":"password","password":"..."}
```

或私钥：

```json
{"type":"private_key","private_key_pem":"...","passphrase":"..."}
```

两个接口都要求 `Authorization: Bearer <credential_rpc.token>`，并且任何超时或非 200
响应都 fail closed。

管理面提供：

- `GET /api/v1/sessions`：活动 SSH 会话快照。
- `GET /api/v1/dashboard`：会话、后端、规则和最近 200 条命令审计的聚合数据。

管理 API 要求 `Authorization: Bearer <admin.token>`。返回的后端信息不包含
`credential_ref`、密码或私钥。

## 测试

核心单元测试覆盖 allow/warn/deny、复合命令、CRLF、退格和控制序列。容量脚本需要
`pip install asyncssh`：

```powershell
python tools/load_test.py -n 1000 --hold 60
```

容量验收必须连接真实测试后端，同时观察成功率、握手延迟、RSS、线程数、CPU、审计
吞吐和 RPC 压力；只打开 TCP socket 不算 SSH 并发验收。

本项目的可重复端到端测试：

```powershell
python tools/e2e_test.py
python tools/capacity_test.py -n 1000 --parallel 75
```

实测环境和结果见 [docs/TEST_REPORT.md](docs/TEST_REPORT.md)。

课程答辩可使用一键本地环境：

```powershell
python tools/demo_lab.py --proxy work/real-build/ssh-guardian.exe
```

完整演示顺序和常见问题见 [docs/DEFENSE_DEMO.md](docs/DEFENSE_DEMO.md)。
