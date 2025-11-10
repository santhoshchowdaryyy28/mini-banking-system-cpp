
// server_login.cpp - C++ web server with login/session + simple UI
// Requires header-only cpp-httplib: https://github.com/yhirose/cpp-httplib
// Compile (Linux/Mac): g++ -std=c++17 server_login.cpp -o bank_web -lpthread
// Compile (Windows MinGW): g++ -std=c++17 server_login.cpp -o bank_web.exe -lws2_32
#include <iostream>
#include <fstream>
#include <sstream>
#include <unordered_map>
#include <vector>
#include <string>
#include <optional>
#include <chrono>
#include <ctime>
#include <algorithm>
#include <random>

#include "httplib.h"

using namespace std;

struct Account { long long id{}; string name; string pin; long long balance{0}; };
static const string ACCOUNTS_FILE = "accounts.csv";
static const string TXN_FILE = "transactions.csv";

vector<string> split_csv_simple(const string& line) {
    vector<string> out; string cell; stringstream ss(line);
    while (getline(ss, cell, ',')) out.push_back(cell);
    if (!line.empty() && line.back()==',') out.push_back("");
    return out;
}

string nowISO(){
    using namespace std::chrono;
    auto t = system_clock::to_time_t(system_clock::now());
    std::tm tm{};
#ifdef _WIN32
    localtime_s(&tm,&t);
#else
    localtime_r(&t,&tm);
#endif
    char buf[32];
    strftime(buf,sizeof(buf),"%Y-%m-%d %H:%M:%S",&tm);
    return string(buf);
}

string rand_token(size_t n=32){
    static const char* hex="0123456789abcdef";
    random_device rd; mt19937 gen(rd()); uniform_int_distribution<int> dis(0,15);
    string s; s.reserve(n);
    for(size_t i=0;i<n;i++) s.push_back(hex[dis(gen)]);
    return s;
}

class Bank{
    unordered_map<long long,Account> db; long long nextId=100000001;
    void load(){ ifstream in(ACCOUNTS_FILE); if(!in) return; string line;
        while(getline(in,line)){ if(line.empty()) continue; auto c=split_csv_simple(line); if(c.size()<4) continue;
            try{ Account a; a.id=stoll(c[0]); a.name=c[1]; a.pin=c[2]; a.balance=stoll(c[3]); db[a.id]=a; nextId=max(nextId,a.id+1);}catch(...){} } }
    void save(){ ofstream out(ACCOUNTS_FILE,ios::trunc); for(auto &kv:db){ auto &a=kv.second; out<<a.id<<","<<a.name<<","<<a.pin<<","<<a.balance<<"\n"; } }
    void log(const string&type, optional<long long> from, optional<long long> to, long long amt, long long post){ ofstream o(TXN_FILE,ios::app); o<<nowISO()<<","<<type<<","<<(from?to_string(*from):"")<<","<<(to?to_string(*to):"")<<","<<amt<<","<<post<<"\n"; }
    bool checkPin(long long id,const string&pin){ auto it=db.find(id); return it!=db.end() && it->second.pin==pin; }
public:
    Bank(){ load(); }
    long long create(const string&name,const string&pin,long long init){ if(init<0) throw runtime_error("Initial deposit cannot be negative"); Account a; a.id=nextId++; a.name=name; a.pin=pin; a.balance=init; db[a.id]=a; save(); log("OPEN",nullopt,a.id,init,a.balance); return a.id; }
    void deposit(long long id,long long amt){ if(amt<=0) throw runtime_error("Amount must be positive"); auto it=db.find(id); if(it==db.end()) throw runtime_error("Account not found"); it->second.balance+=amt; save(); log("DEPOSIT",nullopt,id,amt,it->second.balance); }
    void withdraw(long long id,const string&pin,long long amt){ if(amt<=0) throw runtime_error("Amount must be positive"); if(!checkPin(id,pin)) throw runtime_error("Invalid account or PIN"); auto &a=db[id]; if(a.balance<amt) throw runtime_error("Insufficient funds"); a.balance-=amt; save(); log("WITHDRAW",id,nullopt,amt,a.balance); }
    void transfer(long long from,const string&pin,long long to,long long amt){ if(amt<=0) throw runtime_error("Amount must be positive"); if(!checkPin(from,pin)) throw runtime_error("Invalid account or PIN"); auto itF=db.find(from); if(itF==db.end()) throw runtime_error("Sender not found"); auto itT=db.find(to); if(itT==db.end()) throw runtime_error("Receiver not found"); if(itF->second.balance<amt) throw runtime_error("Insufficient funds"); itF->second.balance-=amt; itT->second.balance+=amt; save(); log("TRANSFER",from,to,amt,itF->second.balance); }
    long long balance(long long id,const string&pin){ if(!checkPin(id,pin)) throw runtime_error("Invalid account or PIN"); return db[id].balance; }
};

// very small in-memory sessions: sid -> (id,pin)
unordered_map<string, pair<long long,string>> sessions;

static const string INDEX_HTML = R"HTML(<!doctype html>
<html><head><meta charset="utf-8"><meta name="viewport" content="width=device-width,initial-scale=1">
<title>Mini Bank (Login)</title>
<style>
body{font-family:system-ui,Segoe UI,Roboto,Arial;margin:24px;max-width:860px}
.card{border:1px solid #ddd;border-radius:14px;padding:16px;margin:12px 0;box-shadow:0 2px 6px rgba(0,0,0,.06)}
label{display:block;margin:.5rem 0 .25rem} input{width:100%;padding:.55rem;border:1px solid #bbb;border-radius:10px}
button{padding:.55rem 1rem;border:0;border-radius:10px;cursor:pointer}
.row{display:grid;grid-template-columns:1fr 1fr;gap:12px} .ok{color:#146c43} .err{color:#b02a37} .right{float:right}
.hidden{display:none}
</style>
</head>
<body>
<h1>Mini Banking System — Login Demo</h1>
<div id="auth" class="card">
  <h3>Login</h3>
  <div class="row">
    <div><label>Account ID</label><input id="l_id" type="number"></div>
    <div><label>PIN</label><input id="l_pin"></div>
  </div>
  <button onclick="login()">Login</button>
  <button class="right" onclick="logout()">Logout</button>
  <p id="who"></p>
</div>

<div id="create_card" class="card">
  <h3>Create Account</h3>
  <label>Name</label><input id="c_name">
  <label>PIN (4 digits)</label><input id="c_pin">
  <label>Initial Deposit</label><input id="c_init" type="number" value="0">
  <button onclick="create()">Create</button>
</div>

<div id="app" class="hidden">
  <div class="card">
    <h3>Deposit</h3>
    <label>Amount</label><input id="d_amt" type="number">
    <button onclick="deposit()">Deposit</button>
  </div>

  <div class="card">
    <h3>Withdraw</h3>
    <label>Amount</label><input id="w_amt" type="number">
    <button onclick="withdraw()">Withdraw</button>
  </div>

  <div class="card">
    <h3>Transfer</h3>
    <div class="row">
      <div><label>To Account</label><input id="t_to" type="number"></div>
      <div><label>Amount</label><input id="t_amt" type="number"></div>
    </div>
    <button onclick="transfer()">Transfer</button>
  </div>

  <div class="card">
    <h3>Check Balance</h3>
    <button onclick="balance()">Refresh</button>
    <div id="balance_out"></div>
  </div>
</div>

<div id="msg"></div>

<script>
function show(m, ok=true){ const el=document.getElementById('msg'); el.innerHTML=`<p class="${ok?'ok':'err'}">${m}</p>`; setTimeout(()=>{el.innerHTML='';},4000); }
async function post(path, data){ const body=new URLSearchParams(data).toString(); const r= await fetch(path,{method:'POST', headers:{'Content-Type':'application/x-www-form-urlencoded'}, body}); const t=await r.text(); if(!r.ok) throw new Error(t||('HTTP '+r.status)); return t; }
async function get(path){ const r= await fetch(path); const t=await r.text(); if(!r.ok) throw new Error(t||('HTTP '+r.status)); return t; }

function setAppVisible(isLogged){
  document.getElementById('app').classList.toggle('hidden', !isLogged);
  document.getElementById('who').textContent = isLogged ? 'Logged in' : 'Not logged in';
}

async function login(){ try{ await post('/login',{id:l_id.value,pin:l_pin.value}); setAppVisible(true); show('Logged in'); }catch(e){ show(e.message,false);} }
async function logout(){ try{ await post('/logout',{}); setAppVisible(false); show('Logged out'); }catch(e){ show(e.message,false);} }

async function create(){ try{ const id=await post('/create',{name:c_name.value,pin:c_pin.value,init:c_init.value||0}); show('Created account '+id); }catch(e){ show(e.message,false);} }
async function deposit(){ try{ await post('/deposit',{amount:d_amt.value}); show('Deposited'); }catch(e){ show(e.message,false);} }
async function withdraw(){ try{ await post('/withdraw',{amount:w_amt.value}); show('Withdrawn'); }catch(e){ show(e.message,false);} }
async function transfer(){ try{ await post('/transfer',{to:t_to.value,amount:t_amt.value}); show('Transferred'); }catch(e){ show(e.message,false);} }
async function balance(){ try{ const v= await get('/balance'); document.getElementById('balance_out').innerText='Balance: '+v; show('Fetched balance'); }catch(e){ show(e.message,false);} }

setAppVisible(false);
</script>
</body></html>)HTML";

long long to_ll(const string&s){ if(s.empty()) throw runtime_error("Missing number"); return stoll(s); }

pair<bool, string> get_cookie_sid(const httplib::Request& req){
    if (!req.has_header("Cookie")) return {false, ""};
    auto ck = req.get_header_value("Cookie");
    // very naive parsing
    auto pos = ck.find("sid=");
    if (pos == string::npos) return {false, ""};
    string val = ck.substr(pos+4);
    auto sc = val.find(';');
    if (sc != string::npos) val = val.substr(0, sc);
    return {true, val};
}

int main(){
    ios::sync_with_stdio(false); cin.tie(nullptr);
    Bank bank;
    httplib::Server svr;

    // serve UI
    svr.Get("/", [](const httplib::Request&, httplib::Response&res){
        res.set_content(INDEX_HTML, "text/html");
    });

    auto getv = [](const httplib::Request&req, const char*key){ auto it=req.params.find(key); if(it==req.params.end()) return string(); return it->second; };

    // Auth
    svr.Post("/login", [&](const httplib::Request&req, httplib::Response&res){
        try{
            long long id = to_ll(getv(req,"id"));
            string pin = getv(req,"pin");
            // we do a quick check by asking for balance (throws if invalid)
            try{ (void)bank.balance(id, pin); } catch(...){ throw runtime_error("Invalid account or PIN"); }
            string sid = rand_token(32);
            sessions[sid] = {id, pin};
            res.set_header("Set-Cookie", ("sid="+sid+"; Path=/; HttpOnly").c_str());
            res.set_content("OK","text/plain");
        }catch(const exception&e){ res.status=400; res.set_content(e.what(),"text/plain"); }
    });

    svr.Post("/logout", [&](const httplib::Request&req, httplib::Response&res){
        auto [ok, sid] = get_cookie_sid(req);
        if (ok) sessions.erase(sid);
        res.set_header("Set-Cookie", "sid=; Path=/; Max-Age=0");
        res.set_content("OK","text/plain");
    });

    auto require_login = [&](const httplib::Request&req)->pair<long long,string>{
        auto [ok, sid] = get_cookie_sid(req);
        if(!ok) throw runtime_error("Not logged in");
        auto it = sessions.find(sid);
        if(it==sessions.end()) throw runtime_error("Session expired");
        return it->second; // (id,pin)
    };

    // Create account (no login required)
    svr.Post("/create", [&](const httplib::Request&req, httplib::Response&res){
        try{
            string name=getv(req,"name"), pin=getv(req,"pin");
            long long init=0; string si=getv(req,"init"); if(!si.empty()) init=stoll(si);
            auto id = bank.create(name,pin,init); res.set_content(to_string(id),"text/plain");
        }catch(const exception&e){ res.status=400; res.set_content(e.what(),"text/plain"); }
    });

    // Actions require login
    svr.Post("/deposit", [&](const httplib::Request&req, httplib::Response&res){
        try{
            auto [id,pin] = require_login(req);
            long long amt=to_ll(getv(req,"amount"));
            bank.deposit(id,amt); res.set_content("OK","text/plain");
        }catch(const exception&e){ res.status=400; res.set_content(e.what(),"text/plain"); }
    });

    svr.Post("/withdraw", [&](const httplib::Request&req, httplib::Response&res){
        try{
            auto [id,pin] = require_login(req);
            long long amt=to_ll(getv(req,"amount"));
            bank.withdraw(id,pin,amt); res.set_content("OK","text/plain");
        }catch(const exception&e){ res.status=400; res.set_content(e.what(),"text/plain"); }
    });

    svr.Post("/transfer", [&](const httplib::Request&req, httplib::Response&res){
        try{
            auto [from,pin] = require_login(req);
            long long to=to_ll(getv(req,"to"));
            long long amt=to_ll(getv(req,"amount"));
            bank.transfer(from,pin,to,amt); res.set_content("OK","text/plain");
        }catch(const exception&e){ res.status=400; res.set_content(e.what(),"text/plain"); }
    });

    svr.Get("/balance", [&](const httplib::Request&req, httplib::Response&res){
        try{
            auto [id,pin] = require_login(req);
            long long b=bank.balance(id,pin); res.set_content(to_string(b),"text/plain");
        }catch(const exception&e){ res.status=400; res.set_content(e.what(),"text/plain"); }
    });

    std::cout << "Server running on http://localhost:8080\n";
    svr.listen("0.0.0.0", 8080);
    return 0;
}
