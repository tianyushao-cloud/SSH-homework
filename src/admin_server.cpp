#include "guardian/admin_server.hpp"
#include <chrono>
#include <deque>
#include <fstream>
#include <httplib.h>
#include <nlohmann/json.hpp>
#include <string_view>
#include <utility>

namespace guardian {
namespace {

constexpr std::string_view kIndex = R"HTML(<!doctype html>
<html lang="zh-CN">
<head>
  <meta charset="utf-8">
  <meta name="viewport" content="width=device-width,initial-scale=1">
  <title>SSH Guardian · 安全运维中心</title>
  <style>
    :root{
      color-scheme:dark;--bg:#06101f;--panel:#0d1b2f;--panel2:#11243d;
      --line:#233c5c;--text:#eaf3ff;--muted:#8fa7c3;--blue:#55b7ff;
      --cyan:#45e0d0;--green:#52e39b;--amber:#ffca62;--red:#ff6b7d;
      --shadow:0 20px 55px rgba(0,0,0,.28)
    }
    *{box-sizing:border-box}body{margin:0;background:
      radial-gradient(circle at 8% -10%,rgba(48,130,255,.22),transparent 30%),
      radial-gradient(circle at 92% 0,rgba(69,224,208,.12),transparent 26%),var(--bg);
      color:var(--text);font:14px/1.55 Inter,"Segoe UI","Microsoft YaHei",system-ui,sans-serif}
    button{font:inherit}.shell{max-width:1580px;margin:auto;padding:0 28px 42px}
    header{height:86px;display:flex;align-items:center;justify-content:space-between;
      border-bottom:1px solid rgba(143,167,195,.16)}
    .brand{display:flex;align-items:center;gap:14px}.logo{width:42px;height:42px;border-radius:13px;
      display:grid;place-items:center;background:linear-gradient(135deg,var(--blue),var(--cyan));
      color:#06101f;font-weight:900;box-shadow:0 8px 24px rgba(69,224,208,.25)}
    .brand h1{font-size:20px;margin:0;letter-spacing:.3px}.brand p{margin:2px 0 0;color:var(--muted);font-size:12px}
    .live{display:flex;align-items:center;gap:10px;color:var(--muted);font-size:13px}
    .dot{width:9px;height:9px;border-radius:50%;background:var(--green);box-shadow:0 0 16px var(--green)}
    .dot.bad{background:var(--red);box-shadow:0 0 16px var(--red)}
    .hero{display:grid;grid-template-columns:1.4fr .8fr;gap:18px;margin:26px 0 18px}
    .hero-main,.flow-card,.card{background:linear-gradient(155deg,rgba(17,36,61,.96),rgba(9,24,43,.95));
      border:1px solid var(--line);border-radius:18px;box-shadow:var(--shadow)}
    .hero-main{padding:26px 28px;position:relative;overflow:hidden}
    .hero-main:after{content:"";position:absolute;width:230px;height:230px;border-radius:50%;
      right:-70px;top:-110px;background:rgba(85,183,255,.09)}
    .eyebrow{color:var(--cyan);text-transform:uppercase;letter-spacing:1.6px;font-size:11px;font-weight:800}
    .hero h2{font-size:28px;margin:7px 0 8px}.hero-main>p{color:var(--muted);max-width:760px;margin:0}
    .flow-card{padding:22px}.flow-title{font-weight:800;margin-bottom:18px}
    .flow{display:flex;align-items:center;justify-content:center;gap:9px}.node{min-width:88px;text-align:center;
      padding:12px 10px;border:1px solid var(--line);border-radius:12px;background:#0a182b}
    .node strong{display:block;font-size:12px}.node span{font-size:10px;color:var(--muted)}
    .arrow{color:var(--cyan);font-size:20px}
    .metrics{display:grid;grid-template-columns:repeat(5,1fr);gap:14px;margin-bottom:18px}
    .metric{padding:18px;border:1px solid var(--line);border-radius:16px;background:rgba(13,27,47,.88)}
    .metric-top{display:flex;align-items:center;justify-content:space-between;color:var(--muted);font-size:12px}
    .metric-icon{width:28px;height:28px;border-radius:9px;display:grid;place-items:center;background:#142b48}
    .metric-value{font-size:28px;font-weight:850;margin-top:10px}.metric small{color:var(--muted)}
    .ok{color:var(--green)}.warn{color:var(--amber)}.deny{color:var(--red)}.info{color:var(--blue)}
    .grid{display:grid;grid-template-columns:1.25fr .75fr;gap:18px;margin-bottom:18px}
    .card{padding:21px}.card-head{display:flex;align-items:flex-start;justify-content:space-between;gap:14px;margin-bottom:17px}
    .card h3{font-size:16px;margin:0}.card-sub{color:var(--muted);font-size:12px;margin-top:3px}
    .badge{display:inline-flex;align-items:center;gap:6px;padding:4px 9px;border-radius:999px;font-size:11px;font-weight:800;
      border:1px solid currentColor;background:rgba(255,255,255,.03)}
    .badge.allow{color:var(--green)}.badge.warn{color:var(--amber)}.badge.deny{color:var(--red)}
    .badge.neutral{color:var(--blue)}
    table{width:100%;border-collapse:collapse}th{text-align:left;color:var(--muted);font-size:11px;
      font-weight:700;padding:9px 10px;border-bottom:1px solid var(--line);white-space:nowrap}
    td{padding:12px 10px;border-bottom:1px solid rgba(35,60,92,.62);vertical-align:middle}
    tbody tr:hover{background:rgba(85,183,255,.045)}.mono{font-family:"Cascadia Code",Consolas,monospace}
    .empty{text-align:center;color:var(--muted);padding:28px 10px}
    .capabilities{display:grid;grid-template-columns:1fr 1fr;gap:10px}
    .cap{display:flex;gap:10px;padding:12px;border-radius:12px;background:#0a182a;border:1px solid rgba(35,60,92,.75)}
    .cap-mark{width:25px;height:25px;flex:0 0 25px;border-radius:8px;display:grid;place-items:center;
      color:var(--green);background:rgba(82,227,155,.1);font-weight:900}
    .cap strong{font-size:12px;display:block}.cap span{font-size:10px;color:var(--muted)}
    .backend-list,.rule-list{display:grid;gap:10px}.backend,.rule{padding:13px;border-radius:12px;
      background:#0a182a;border:1px solid rgba(35,60,92,.75)}
    .backend-top,.rule-top{display:flex;justify-content:space-between;gap:10px}.backend strong,.rule strong{font-size:12px}
    .backend-meta,.rule-pattern{font-size:11px;color:var(--muted);margin-top:5px;word-break:break-all}
    .audit-card{margin-bottom:18px}.filters{display:flex;gap:7px;flex-wrap:wrap}
    .filter{border:1px solid var(--line);color:var(--muted);background:#0a182a;border-radius:9px;padding:6px 10px;cursor:pointer}
    .filter:hover,.filter.active{color:var(--text);border-color:var(--blue);background:rgba(85,183,255,.1)}
    .command{font-weight:750;color:#fff;max-width:520px;overflow:hidden;text-overflow:ellipsis;white-space:nowrap}
    .message{color:var(--muted);font-size:11px;margin-top:2px}.time{color:var(--muted);font-size:11px;white-space:nowrap}
    .bars{display:flex;height:8px;overflow:hidden;border-radius:999px;background:#071322;margin-top:14px}
    .bar{min-width:0;transition:width .35s ease}.bar.allow{background:var(--green)}
    .bar.warn{background:var(--amber)}.bar.deny{background:var(--red)}
    footer{color:var(--muted);font-size:11px;text-align:center;padding-top:8px}
    @media(max-width:1050px){.hero,.grid{grid-template-columns:1fr}.metrics{grid-template-columns:repeat(2,1fr)}}
    @media(max-width:700px){.shell{padding:0 14px 28px}.metrics{grid-template-columns:1fr 1fr}
      .capabilities{grid-template-columns:1fr}.table-wrap{overflow:auto}.hero h2{font-size:23px}
      header{height:74px}.live span:last-child{display:none}}
  </style>
</head>
<body>
<div class="shell">
  <header>
    <div class="brand"><div class="logo">SG</div><div><h1>SSH Guardian</h1><p>安全运维可视化中心</p></div></div>
    <div class="live"><i id="liveDot" class="dot"></i><span id="liveText">数据同步中</span><span id="lastUpdate">--</span></div>
  </header>

  <section class="hero">
    <div class="hero-main">
      <div class="eyebrow">Secure access gateway</div>
      <h2>让每一次 SSH 操作都清晰可见</h2>
      <p>集中呈现身份认证、代理转发、命令审计、告警阻断与在线会话状态。页面每 2 秒自动刷新。</p>
    </div>
    <div class="flow-card">
      <div class="flow-title">双 SSH 会话链路</div>
      <div class="flow">
        <div class="node"><strong>SSH 客户端</strong><span>用户入口</span></div><div class="arrow">›</div>
        <div class="node"><strong>Guardian</strong><span>审计与策略</span></div><div class="arrow">›</div>
        <div class="node"><strong>后端服务器</strong><span>凭据代填</span></div>
      </div>
    </div>
  </section>

  <section class="metrics">
    <div class="metric"><div class="metric-top"><span>活动会话</span><i class="metric-icon">⌁</i></div><div id="mSessions" class="metric-value info">0</div><small>实时在线连接</small></div>
    <div class="metric"><div class="metric-top"><span>后端目标</span><i class="metric-icon">▦</i></div><div id="mBackends" class="metric-value">0</div><small>已配置服务器</small></div>
    <div class="metric"><div class="metric-top"><span>审计命令</span><i class="metric-icon">⌘</i></div><div id="mCommands" class="metric-value">0</div><small>累计记录事件</small></div>
    <div class="metric"><div class="metric-top"><span>告警命令</span><i class="metric-icon">!</i></div><div id="mWarn" class="metric-value warn">0</div><small>已提示并放行</small></div>
    <div class="metric"><div class="metric-top"><span>阻止命令</span><i class="metric-icon">×</i></div><div id="mDeny" class="metric-value deny">0</div><small>已执行安全拦截</small></div>
  </section>

  <section class="grid">
    <article class="card">
      <div class="card-head"><div><h3>当前登录会话</h3><div class="card-sub">客户端、用户、目标与实时流量</div></div><span id="sessionBadge" class="badge neutral">0 个在线</span></div>
      <div class="table-wrap"><table><thead><tr><th>会话</th><th>客户端</th><th>用户</th><th>后端</th><th>状态</th><th>上行 / 下行</th><th>连接时间</th></tr></thead><tbody id="sessionRows"></tbody></table></div>
    </article>
    <article class="card">
      <div class="card-head"><div><h3>任务能力覆盖</h3><div class="card-sub">课程设计核心任务可视化</div></div><span class="badge allow">核心闭环</span></div>
      <div class="capabilities">
        <div class="cap"><i class="cap-mark">✓</i><div><strong>认证代填</strong><span id="rpcState">凭据 RPC 已配置</span></div></div>
        <div class="cap"><i class="cap-mark">✓</i><div><strong>代理转发</strong><span>双端 SSH 会话</span></div></div>
        <div class="cap"><i class="cap-mark">✓</i><div><strong>命令审计</strong><span>JSONL 完整记录</span></div></div>
        <div class="cap"><i class="cap-mark">✓</i><div><strong>命令策略</strong><span>允许 / 告警 / 阻止</span></div></div>
        <div class="cap"><i class="cap-mark">✓</i><div><strong>本地配置</strong><span>JSON 解耦参数</span></div></div>
        <div class="cap"><i class="cap-mark">✓</i><div><strong>Web 管理</strong><span>状态自动刷新</span></div></div>
      </div>
    </article>
  </section>

  <section class="grid">
    <article class="card">
      <div class="card-head"><div><h3>后端服务器</h3><div class="card-sub">路由目标与主机密钥保护状态</div></div><span id="backendBadge" class="badge neutral">0 个目标</span></div>
      <div id="backendList" class="backend-list"></div>
    </article>
    <article class="card">
      <div class="card-head"><div><h3>命令策略</h3><div class="card-sub">当前启用的正则规则</div></div><span id="ruleBadge" class="badge neutral">0 条规则</span></div>
      <div id="ruleList" class="rule-list"></div>
    </article>
  </section>

  <article class="card audit-card">
    <div class="card-head">
      <div><h3>实时命令审计</h3><div class="card-sub">最新事件优先，支持按策略结果筛选</div></div>
      <div class="filters"><button class="filter active" data-filter="all">全部</button><button class="filter" data-filter="allow">允许</button><button class="filter" data-filter="warn">告警</button><button class="filter" data-filter="deny">阻止</button></div>
    </div>
    <div class="table-wrap"><table><thead><tr><th>时间</th><th>动作</th><th>命令</th><th>用户</th><th>后端</th><th>客户端</th><th>规则</th></tr></thead><tbody id="auditRows"></tbody></table></div>
    <div class="bars"><i id="barAllow" class="bar allow"></i><i id="barWarn" class="bar warn"></i><i id="barDeny" class="bar deny"></i></div>
  </article>
  <footer>SSH Guardian · 本地课程设计演示控制台 · API 受 Bearer Token 保护</footer>
</div>
<script>
  const token=new URLSearchParams(location.search).get('token')||'';
  let dashboard={audit:{events:[],counts:{allow:0,warn:0,deny:0,total:0}}},filter='all';
  const $=id=>document.getElementById(id);
  const esc=value=>{const e=document.createElement('div');e.textContent=value??'';return e.innerHTML};
  const badge=action=>`<span class="badge ${esc(action)}">${action==='allow'?'允许':action==='warn'?'告警':'阻止'}</span>`;
  const formatTime=ms=>ms?new Date(ms).toLocaleString('zh-CN',{hour12:false}):'--';
  function renderSessions(){
    const rows=dashboard.sessions||[];$('mSessions').textContent=rows.length;$('sessionBadge').textContent=rows.length+' 个在线';
    $('sessionRows').innerHTML=rows.length?rows.map(s=>`<tr><td class="mono">${esc(s.id)}</td><td>${esc(s.client)}</td><td>${esc(s.user)}</td><td><span class="badge neutral">${esc(s.backend)}</span></td><td><span class="badge allow">${esc(s.state)}</span></td><td class="mono">${s.bytes_up} / ${s.bytes_down}</td><td class="time">${esc(s.connected_at)}</td></tr>`).join(''):'<tr><td class="empty" colspan="7">暂无活动会话。连接 SSH 客户端后将在这里实时显示。</td></tr>';
  }
  function renderBackends(){
    const items=dashboard.backends||[];$('mBackends').textContent=items.length;$('backendBadge').textContent=items.length+' 个目标';
    $('backendList').innerHTML=items.map(b=>`<div class="backend"><div class="backend-top"><strong>${esc(b.id)}</strong><span class="badge ${b.host_key_pinned?'allow':'deny'}">${b.host_key_pinned?'指纹已固定':'未固定指纹'}</span></div><div class="backend-meta mono">${esc(b.host)}:${b.port} · ${esc(b.username)}</div></div>`).join('')||'<div class="empty">未配置后端服务器</div>';
  }
  function renderRules(){
    const items=dashboard.rules||[];$('ruleBadge').textContent=items.length+' 条规则';
    $('ruleList').innerHTML=items.map(r=>`<div class="rule"><div class="rule-top"><strong>${esc(r.id)}</strong>${badge(r.action)}</div><div class="rule-pattern mono">${esc(r.pattern)}</div><div class="message">${esc(r.message)}</div></div>`).join('')||'<div class="empty">当前未配置命令规则</div>';
  }
  function renderAudit(){
    const a=dashboard.audit||{},counts=a.counts||{},events=(a.events||[]).filter(e=>filter==='all'||e.action===filter);
    $('mCommands').textContent=counts.total||0;$('mWarn').textContent=counts.warn||0;$('mDeny').textContent=counts.deny||0;
    $('auditRows').innerHTML=events.length?events.map(e=>`<tr><td class="time">${formatTime(e.timestamp_ms)}</td><td>${badge(e.action)}</td><td><div class="command mono" title="${esc(e.command)}">${esc(e.command)}</div><div class="message">${esc(e.message)}</div></td><td>${esc(e.user)}</td><td>${esc(e.backend)}</td><td class="time">${esc(e.client)}</td><td class="mono">${esc(e.rule_id||'—')}</td></tr>`).join(''):'<tr><td class="empty" colspan="7">暂无符合条件的审计事件。执行 SSH 命令后将在这里显示。</td></tr>';
    const total=Math.max(1,(counts.allow||0)+(counts.warn||0)+(counts.deny||0));
    $('barAllow').style.width=((counts.allow||0)/total*100)+'%';$('barWarn').style.width=((counts.warn||0)/total*100)+'%';$('barDeny').style.width=((counts.deny||0)/total*100)+'%';
  }
  function render(){renderSessions();renderBackends();renderRules();renderAudit();$('rpcState').textContent=dashboard.credential_rpc_configured?'凭据 RPC 已配置':'凭据 RPC 未配置'}
  async function refresh(){
    try{
      const r=await fetch('/api/v1/dashboard',{headers:{Authorization:'Bearer '+token},cache:'no-store'});
      if(!r.ok)throw Error('HTTP '+r.status);dashboard=await r.json();render();
      $('liveDot').className='dot';$('liveText').textContent='系统在线';$('lastUpdate').textContent='更新于 '+new Date().toLocaleTimeString('zh-CN',{hour12:false});
    }catch(e){$('liveDot').className='dot bad';$('liveText').textContent='数据读取失败';$('lastUpdate').textContent=e.message}
  }
  document.querySelectorAll('.filter').forEach(b=>b.addEventListener('click',()=>{document.querySelectorAll('.filter').forEach(x=>x.classList.remove('active'));b.classList.add('active');filter=b.dataset.filter;renderAudit()}));
  refresh();setInterval(refresh,2000);
</script>
</body>
</html>)HTML";

std::string action_name(RuleAction action) {
  switch (action) {
    case RuleAction::allow: return "allow";
    case RuleAction::warn: return "warn";
    case RuleAction::deny: return "deny";
  }
  return "allow";
}

nlohmann::json session_json(const SessionSnapshot& s) {
  return {{"id", s.id}, {"client", s.client}, {"user", s.user},
          {"backend", s.backend}, {"state", s.state},
          {"connected_at", s.connected_at}, {"bytes_up", s.bytes_up},
          {"bytes_down", s.bytes_down}};
}

bool authorize(const httplib::Request& request, httplib::Response& response,
               const Config& config) {
  if (request.get_header_value("Authorization") ==
      "Bearer " + config.admin_token)
    return true;
  response.status = 401;
  response.set_content(R"({"error":"unauthorized"})", "application/json");
  return false;
}

nlohmann::json audit_summary(const std::filesystem::path& path,
                             std::size_t limit = 200) {
  nlohmann::json counts{{"allow", 0}, {"warn", 0}, {"deny", 0}, {"total", 0}};
  std::deque<nlohmann::json> recent;
  std::ifstream input(path);
  std::string line;
  while (std::getline(input, line)) {
    auto event = nlohmann::json::parse(line, nullptr, false);
    if (event.is_discarded() || !event.is_object()) continue;
    const auto action = event.value("action", "allow");
    if (action == "allow" || action == "warn" || action == "deny")
      counts[action] = counts.value(action, 0) + 1;
    counts["total"] = counts.value("total", 0) + 1;
    recent.push_back(std::move(event));
    if (recent.size() > limit) recent.pop_front();
  }
  nlohmann::json events = nlohmann::json::array();
  for (auto it = recent.rbegin(); it != recent.rend(); ++it)
    events.push_back(*it);
  return {{"counts", std::move(counts)}, {"events", std::move(events)}};
}

nlohmann::json dashboard_json(const Config& config,
                              const SessionRegistry& sessions) {
  nlohmann::json session_list = nlohmann::json::array();
  for (const auto& session : sessions.list())
    session_list.push_back(session_json(session));

  nlohmann::json backend_list = nlohmann::json::array();
  for (const auto& backend : config.backends) {
    backend_list.push_back({
        {"id", backend.id}, {"host", backend.host}, {"port", backend.port},
        {"username", backend.username},
        {"host_key_pinned", !backend.host_key_sha256.empty()},
    });
  }

  nlohmann::json rule_list = nlohmann::json::array();
  for (const auto& rule : config.rules) {
    rule_list.push_back({
        {"id", rule.id}, {"pattern", rule.pattern},
        {"action", action_name(rule.action)}, {"message", rule.message},
    });
  }

  const auto generated_at =
      std::chrono::duration_cast<std::chrono::milliseconds>(
          std::chrono::system_clock::now().time_since_epoch()).count();
  return {
      {"generated_at_ms", generated_at},
      {"credential_rpc_configured", !config.credential_rpc_url.empty()},
      {"sessions", std::move(session_list)},
      {"backends", std::move(backend_list)},
      {"rules", std::move(rule_list)},
      {"audit", audit_summary(config.audit_path)},
  };
}

}  // namespace

AdminServer::AdminServer(const Config& config, SessionRegistry& sessions)
    : config_(config), sessions_(sessions),
      server_(std::make_unique<httplib::Server>()) {
  server_->Get("/", [](const httplib::Request&, httplib::Response& response) {
    response.set_header("Cache-Control", "no-store");
    response.set_content(std::string(kIndex), "text/html; charset=utf-8");
  });
  server_->Get("/healthz", [](const httplib::Request&, httplib::Response& response) {
    response.set_content(R"({"status":"ok"})", "application/json");
  });
  server_->Get("/api/v1/sessions",
      [this](const httplib::Request& request, httplib::Response& response) {
        if (!authorize(request, response, config_)) return;
        nlohmann::json body = nlohmann::json::array();
        for (const auto& session : sessions_.list())
          body.push_back(session_json(session));
        response.set_header("Cache-Control", "no-store");
        response.set_content(body.dump(), "application/json");
      });
  server_->Get("/api/v1/dashboard",
      [this](const httplib::Request& request, httplib::Response& response) {
        if (!authorize(request, response, config_)) return;
        response.set_header("Cache-Control", "no-store");
        response.set_content(dashboard_json(config_, sessions_).dump(),
                             "application/json");
      });
}

AdminServer::~AdminServer() { stop(); }

void AdminServer::start() {
  thread_ = std::thread([this] {
    server_->listen(config_.admin_address, config_.admin_port);
  });
}
void AdminServer::stop() {
  if (server_) server_->stop();
  if (thread_.joinable()) thread_.join();
}

}  // namespace guardian
