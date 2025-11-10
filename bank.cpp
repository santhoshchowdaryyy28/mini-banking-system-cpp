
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
#include <limits>

using namespace std;

struct Account {
    long long id{};
    string name;
    string pin; // NOTE: Plain text for simplicity
    long long balance{0};
};

static const string ACCOUNTS_FILE = "accounts.csv";      // id,name,pin,balance
static const string TXN_FILE      = "transactions.csv";  // ts,type,from,to,amount,post_balance

vector<string> split_csv_simple(const string& line) {
    vector<string> out;
    string cell;
    stringstream ss(line);
    while (getline(ss, cell, ',')) out.push_back(cell);
    if (!line.empty() && line.back()==',') out.push_back("");
    return out;
}

string nowISO(){
    using namespace std::chrono;
    auto t = system_clock::to_time_t(system_clock::now());
    std::tm tm{};
#ifdef _WIN32
    localtime_s(&tm, &t);
#else
    localtime_r(&t, &tm);
#endif
    char buf[32];
    strftime(buf, sizeof(buf), "%Y-%m-%d %H:%M:%S", &tm);
    return string(buf);
}

class Bank {
    unordered_map<long long, Account> db; // id -> Account
    long long nextId = 100000001;

    void loadAccounts() {
        ifstream in(ACCOUNTS_FILE);
        if(!in) return;
        string line;
        while (getline(in, line)) {
            if (line.empty()) continue;
            auto c = split_csv_simple(line);
            if (c.size() < 4) continue;
            try {
                Account a;
                a.id = stoll(c[0]);
                a.name = c[1];
                a.pin = c[2];
                a.balance = stoll(c[3]);
                db[a.id] = a;
                nextId = max(nextId, a.id + 1);
            } catch (...) { /* ignore */ }
        }
    }

    void saveAllAccounts() {
        ofstream out(ACCOUNTS_FILE, ios::trunc);
        for (auto &kv : db) {
            const auto &a = kv.second;
            out << a.id << "," << a.name << "," << a.pin << "," << a.balance << "\n";
        }
    }

    void appendTxn(const string &type, optional<long long> from,
                   optional<long long> to, long long amount, long long postBal) {
        ofstream out(TXN_FILE, ios::app);
        out << nowISO() << "," << type << ","
            << (from ? to_string(*from) : "") << ","
            << (to ? to_string(*to) : "") << ","
            << amount << "," << postBal << "\n";
    }

    bool checkPin(long long id, const string &pin){
        auto it = db.find(id);
        return it != db.end() && it->second.pin == pin;
    }

public:
    Bank(){ loadAccounts(); }

    long long createAccount(const string &name, const string &pin, long long initial=0){
        if (initial < 0) throw runtime_error("Initial deposit cannot be negative");
        Account a; a.id = nextId++; a.name = name; a.pin = pin; a.balance = initial;
        db[a.id] = a; saveAllAccounts();
        appendTxn("OPEN", nullopt, a.id, initial, a.balance);
        return a.id;
    }

    long long balanceOf(long long id, const string &pin){
        if(!checkPin(id,pin)) throw runtime_error("Invalid account or PIN");
        return db[id].balance;
    }

    void deposit(long long id, long long amount){
        if(amount <= 0) throw runtime_error("Amount must be positive");
        auto it = db.find(id); if(it==db.end()) throw runtime_error("Account not found");
        it->second.balance += amount; saveAllAccounts();
        appendTxn("DEPOSIT", nullopt, id, amount, it->second.balance);
    }

    void withdraw(long long id, const string &pin, long long amount){
        if(amount <= 0) throw runtime_error("Amount must be positive");
        if(!checkPin(id,pin)) throw runtime_error("Invalid account or PIN");
        auto &acc = db[id]; if(acc.balance < amount) throw runtime_error("Insufficient funds");
        acc.balance -= amount; saveAllAccounts();
        appendTxn("WITHDRAW", id, nullopt, amount, acc.balance);
    }

    void transfer(long long fromId, const string &pin, long long toId, long long amount){
        if(amount <= 0) throw runtime_error("Amount must be positive");
        if(!checkPin(fromId,pin)) throw runtime_error("Invalid account or PIN");
        auto itFrom = db.find(fromId); if(itFrom==db.end()) throw runtime_error("Sender not found");
        auto itTo   = db.find(toId);   if(itTo==db.end())   throw runtime_error("Receiver not found");
        if(itFrom->second.balance < amount) throw runtime_error("Insufficient funds");
        itFrom->second.balance -= amount;
        itTo->second.balance   += amount;
        saveAllAccounts();
        appendTxn("TRANSFER", fromId, toId, amount, itFrom->second.balance);
    }

    void runCLI(){
        while(true){
            cout << "\n==== Mini Banking System ====\n";
            cout << "1. Create Account\n2. Deposit\n3. Withdraw\n4. Transfer\n5. Check Balance\n6. Exit\nChoose: ";
            int ch; if(!(cin>>ch)){ cout<<"\nInvalid input. Exiting.\n"; return; }
            try{
                if(ch==1){
                    string name, pin; long long init;
                    cout<<"Enter name: "; cin.ignore(numeric_limits<streamsize>::max(),'\n'); getline(cin,name);
                    cout<<"Set 4-digit PIN: "; getline(cin,pin);
                    cout<<"Initial deposit (>=0): "; cin>>init;
                    long long id = createAccount(name,pin,init);
                    cout<<"Account created. Your Account No: "<<id<<"\n";
                } else if(ch==2){
                    long long id, amt; cout<<"Account No: "; cin>>id; cout<<"Amount: "; cin>>amt; deposit(id,amt); cout<<"Deposited.\n";
                } else if(ch==3){
                    long long id, amt; string pin; cout<<"Account No: "; cin>>id; cout<<"PIN: "; cin>>pin; cout<<"Amount: "; cin>>amt; withdraw(id,pin,amt); cout<<"Withdrawn.\n";
                } else if(ch==4){
                    long long from,to,amt; string pin; cout<<"From Account: "; cin>>from; cout<<"PIN: "; cin>>pin; cout<<"To Account: "; cin>>to; cout<<"Amount: "; cin>>amt; transfer(from,pin,to,amt); cout<<"Transferred.\n";
                } else if(ch==5){
                    long long id; string pin; cout<<"Account No: "; cin>>id; cout<<"PIN: "; cin>>pin; cout<<"Balance: "<<balanceOf(id,pin)<<"\n";
                } else if(ch==6){
                    cout<<"Bye!\n"; break;
                } else cout<<"Invalid option.\n";
            } catch(const exception &e){ cout<<"Error: "<<e.what()<<"\n"; }
        }
    }
};

int main(){
    ios::sync_with_stdio(false); cin.tie(nullptr);
    Bank bank; bank.runCLI();
    return 0;
}
