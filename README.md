
# Mini Banking System (C++) — Console + Web (with Login)

This package contains:
- **console/** — `bank.cpp` (menu-based console app, saves to CSV)
- **web/** — `server_login.cpp` (C++ web server with login/session and UI)
- **data/** — demo CSVs you can copy next to the executables

> ⚠️ Educational sample. PINs are stored in **plain text**. Do **not** use this in production.

---

## 1) Console App

### Build
Linux/Mac:
```bash
g++ -std=c++17 console/bank.cpp -o bank
```

Windows (MinGW):
```bash
g++ -std=c++17 console/bank.cpp -o bank.exe
```

### Run
```bash
./bank    # or bank.exe
```

The program creates/uses:
- `accounts.csv`
- `transactions.csv`

You can seed with the demo files:
```bash
cp data/accounts.csv .
cp data/transactions.csv .
```

---

## 2) Web App with Login (C++ server + HTML UI)

### Dependency
Download **`httplib.h`** (single header) from the official repo: https://github.com/yhirose/cpp-httplib  
Place it beside `web/server_login.cpp`.

### Build
Linux/Mac:
```bash
g++ -std=c++17 web/server_login.cpp -o bank_web -lpthread
```

Windows (MinGW):
```bash
g++ -std=c++17 web/server_login.cpp -o bank_web.exe -lws2_32
```

### Run
```bash
./bank_web       # or bank_web.exe
# Open http://localhost:8080
```

### How Login Works
- Use **Create Account** to make a user (or copy demo CSVs next to the executable).
- Login with **Account ID + PIN**.
- A simple **session cookie (sid)** is set. All actions (deposit, withdraw, transfer, balance) require login.
- Sessions are **in-memory** (they reset if you restart the server).

### Files
The server reads/writes these in the working directory:
- `accounts.csv` — `id,name,pin,balance`
- `transactions.csv` — `timestamp,type,from,to,amount,post_balance`

You may copy the demo files:
```bash
cp data/accounts.csv .
cp data/transactions.csv .
```

---

## Demo Accounts
- **Alice** — ID `100000001`, PIN `1234`, Balance `12000`
- **Bob** — ID `100000002`, PIN `4321`, Balance `8000`

---

## Notes
- Keep `.csv` files in the same folder as the executable when running.
- If you want a stricter login (hashing PINs, salted hashes), tell me and I’ll add it.
- You can extend features: close account, mini statement (last N transactions), interest, etc.
