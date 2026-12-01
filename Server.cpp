#include "httplib.h"
#include <iostream>
#include <fstream>
#include <sstream>
#include <string>
#include <vector>
#include <map>
#include <queue>
#include <stack>
#include <ctime>
#include <algorithm>
#include <functional>
#include <cctype>

using namespace std;

static string trimNewlines(string s) {
    while (!s.empty() && (s.back() == '\r' || s.back() == '\n')) {
        s.pop_back();
    }
    return s;
}

static string cleanField(string s) {
    s = trimNewlines(s);
    replace(s.begin(), s.end(), ',', ' ');
    return s;
}

static string jsonEscape(const string& s) {
    string out;
    for (char c : s) {
        switch (c) {
            case '"': out += "\\\""; break;
            case '\\': out += "\\\\"; break;
            case '\n': out += "\\n"; break;
            case '\r': out += "\\r"; break;
            case '\t': out += "\\t"; break;
            default: out += c; break;
        }
    }
    return out;
}

static string extractJsonString(const string& body, const string& key) {
    string pattern = "\"" + key + "\"";
    size_t pos = body.find(pattern);
    if (pos == string::npos) return "";
    size_t colon = body.find(':', pos + pattern.size());
    if (colon == string::npos) return "";
    size_t firstQuote = body.find('"', colon + 1);
    if (firstQuote == string::npos) return "";
    size_t endQuote = firstQuote + 1;
    while (endQuote < body.size()) {
        if (body[endQuote] == '\\') {
            endQuote += 2;
            continue;
        }
        if (body[endQuote] == '"') break;
        endQuote++;
    }
    if (endQuote >= body.size()) return "";
    return body.substr(firstQuote + 1, endQuote - (firstQuote + 1));
}

static double extractJsonNumber(const string& body, const string& key, double fallback = 0.0) {
    string pattern = "\"" + key + "\"";
    size_t pos = body.find(pattern);
    if (pos == string::npos) return fallback;
    size_t colon = body.find(':', pos + pattern.size());
    if (colon == string::npos) return fallback;
    size_t start = body.find_first_not_of(" \t\r\n", colon + 1);
    if (start == string::npos) return fallback;
    size_t end = start;
    while (end < body.size() &&
           (isdigit(static_cast<unsigned char>(body[end])) ||
            body[end] == '.' || body[end] == '-' || body[end] == '+')) {
        end++;
    }
    try {
        return stod(body.substr(start, end - start));
    } catch (...) {
        return fallback;
    }
}

class BankBackend {
public:
    struct AccountNode {
        string account_number;
        string name;
        string dob;
        string age;
        string address;
        string phone;
        string balance;
        string acc_type;
        string creation_date;
        string last_transaction;
        AccountNode* left;
        AccountNode* right;

        AccountNode(string acc_no, string n, string d, string a,
                    string addr, string ph, string bal, string type, string date)
            : account_number(acc_no), name(n), dob(d), age(a),
              address(addr), phone(ph), balance(bal), acc_type(type),
              creation_date(date), last_transaction(date), left(nullptr), right(nullptr) {}
    };

    AccountNode* root = nullptr;
    map<string, string> accountCredentials;
    map<string, string> employeeCredentials;
    vector<string> transactionHistory;
    queue<string> serviceQueue;
    stack<string> recentTransactions;

    BankBackend() {
        loadCredentials();
        loadAccountsFromFile();
    }

    ~BankBackend() {
        clearTree(root);
    }

    void clearTree(AccountNode* node) {
        if (!node) return;
        clearTree(node->left);
        clearTree(node->right);
        delete node;
    }

    AccountNode* insert(AccountNode* node, string acc_no, string n, string d, string a,
                        string addr, string ph, string bal, string type, string date) {
        if (!node) {
            return new AccountNode(acc_no, n, d, a, addr, ph, bal, type, date);
        }
        if (acc_no < node->account_number) {
            node->left = insert(node->left, acc_no, n, d, a, addr, ph, bal, type, date);
        } else if (acc_no > node->account_number) {
            node->right = insert(node->right, acc_no, n, d, a, addr, ph, bal, type, date);
        }
        return node;
    }

    AccountNode* search(AccountNode* node, const string& acc_no) {
        if (!node || node->account_number == acc_no) return node;
        if (acc_no < node->account_number) return search(node->left, acc_no);
        return search(node->right, acc_no);
    }

    void loadCredentials() {
        ifstream accFile("Account_info.csv");
        if (accFile.is_open()) {
            string line;
            while (getline(accFile, line)) {
                line = trimNewlines(line);
                size_t pos = line.find(',');
                if (pos != string::npos) {
                    accountCredentials[line.substr(0, pos)] = line.substr(pos + 1);
                }
            }
            accFile.close();
        }

        ifstream empFile("Employee_info.csv");
        if (empFile.is_open()) {
            string line;
            while (getline(empFile, line)) {
                line = trimNewlines(line);
                size_t pos = line.find(',');
                if (pos != string::npos) {
                    employeeCredentials[line.substr(0, pos)] = line.substr(pos + 1);
                }
            }
            empFile.close();
        } else {
            employeeCredentials["admin"] = "admin123";
            saveEmployeeCredentials();
        }
    }

    void saveEmployeeCredentials() {
        ofstream empFile("Employee_info.csv");
        if (empFile.is_open()) {
            for (const auto& pair : employeeCredentials) {
                empFile << pair.first << "," << pair.second << "\n";
            }
            empFile.close();
        }
    }

    void saveAccountCredential(const string& acc_no, const string& pass) {
        accountCredentials[acc_no] = pass;
        ofstream accFile("Account_info.csv", ios::app);
        if (accFile.is_open()) {
            accFile << acc_no << "," << pass << "\n";
            accFile.close();
        }
    }

    void loadAccountsFromFile() {
        ifstream file("Bank_Record.csv");
        if (!file.is_open()) return;
        string line;
        while (getline(file, line)) {
            line = trimNewlines(line);
            if (line.empty()) continue;
            vector<string> tokens;
            string token;
            size_t pos = 0;
            while ((pos = line.find(',')) != string::npos) {
                token = line.substr(0, pos);
                tokens.push_back(token);
                line.erase(0, pos + 1);
            }
            tokens.push_back(line);
            if (tokens.size() >= 9) {
                root = insert(root, tokens[0], tokens[1], tokens[2], tokens[3],
                              tokens[4], tokens[5], tokens[6], tokens[7], tokens[8]);
            }
        }
        file.close();
    }

    void saveAccountsToFile() {
        ofstream file("Bank_Record.csv");
        if (!file.is_open()) return;
        saveAccountsHelper(root, file);
        file.close();
    }

    void saveAccountsHelper(AccountNode* node, ofstream& file) {
        if (!node) return;
        saveAccountsHelper(node->left, file);
        file << cleanField(node->account_number) << ","
             << cleanField(node->name) << ","
             << cleanField(node->dob) << ","
             << cleanField(node->age) << ","
             << cleanField(node->address) << ","
             << cleanField(node->phone) << ","
             << cleanField(node->balance) << ","
             << cleanField(node->acc_type) << ","
             << cleanField(node->creation_date) << "\n";
        saveAccountsHelper(node->right, file);
    }

    string accountToJson(AccountNode* n) {
        return string("{") +
            "\"account_number\":\"" + jsonEscape(n->account_number) + "\"," +
            "\"name\":\"" + jsonEscape(n->name) + "\"," +
            "\"dob\":\"" + jsonEscape(n->dob) + "\"," +
            "\"age\":\"" + jsonEscape(n->age) + "\"," +
            "\"address\":\"" + jsonEscape(n->address) + "\"," +
            "\"phone\":\"" + jsonEscape(n->phone) + "\"," +
            "\"balance\":\"" + jsonEscape(n->balance) + "\"," +
            "\"acc_type\":\"" + jsonEscape(n->acc_type) + "\"," +
            "\"creation_date\":\"" + jsonEscape(n->creation_date) + "\"" +
        "}";
    }

    string allAccountsJson() {
        vector<string> items;
        function<void(AccountNode*)> walk = [&](AccountNode* node) {
            if (!node) return;
            walk(node->left);
            items.push_back(accountToJson(node));
            walk(node->right);
        };
        walk(root);
        string out = "[";
        for (size_t i = 0; i < items.size(); i++) {
            if (i > 0) out += ",";
            out += items[i];
        }
        out += "]";
        return out;
    }

    string historyJson() {
        stack<string> temp = recentTransactions;
        vector<string> items;
        int count = 0;
        while (!temp.empty() && count < 10) {
            items.push_back("\"" + jsonEscape(temp.top()) + "\"");
            temp.pop();
            count++;
        }
        string out = "[";
        for (size_t i = 0; i < items.size(); i++) {
            if (i > 0) out += ",";
            out += items[i];
        }
        out += "]";
        return out;
    }

    string queueJson() {
        queue<string> temp = serviceQueue;
        vector<string> items;
        while (!temp.empty()) {
            items.push_back("\"" + jsonEscape(temp.front()) + "\"");
            temp.pop();
        }
        string out = "[";
        for (size_t i = 0; i < items.size(); i++) {
            if (i > 0) out += ",";
            out += items[i];
        }
        out += "]";
        return out;
    }
};

static string readHtmlFile(const string& path) {
    ifstream f(path);
    if (!f.is_open()) return "";
    ostringstream ss;
    ss << f.rdbuf();
    return ss.str();
}

int main() {
    BankBackend bank;
    httplib::Server svr;

    svr.Get("/", [](const httplib::Request&, httplib::Response& res) {
        string html = readHtmlFile("index.html");
        if (html.empty()) {
            res.status = 404;
            res.set_content("index.html not found in current directory.", "text/plain");
            return;
        }
        res.set_content(html, "text/html; charset=utf-8");
    });

    svr.Get("/api/state", [&](const httplib::Request&, httplib::Response& res) {
        string json = string("{") +
            "\"accounts\":" + bank.allAccountsJson() + "," +
            "\"recentTransactions\":" + bank.historyJson() + "," +
            "\"serviceQueue\":" + bank.queueJson() +
        "}";
        res.set_content(json, "application/json");
    });

    svr.Post("/api/login/customer", [&](const httplib::Request& req, httplib::Response& res) {
        string acc = extractJsonString(req.body, "account_number");
        string pass = extractJsonString(req.body, "password");
        auto it = bank.accountCredentials.find(acc);
        if (it != bank.accountCredentials.end() && it->second == pass) {
            if (!bank.search(bank.root, acc)) {
                time_t now = time(0);
                string dt = trimNewlines(ctime(&now));
                bank.root = bank.insert(bank.root, acc, "Customer " + acc, "01/01/2000", "26",
                                        "Not Specified", "0000000000", "0.00", "Saving", dt);
                bank.saveAccountsToFile();
            }
            res.set_content("{\"ok\":true,\"message\":\"Login successful!\"}", "application/json");
        } else {
            res.status = 401;
            res.set_content("{\"ok\":false,\"message\":\"Invalid Account Number or Password!\"}", "application/json");
        }
    });

    svr.Post("/api/login/employee", [&](const httplib::Request& req, httplib::Response& res) {
        string emp = extractJsonString(req.body, "emp_id");
        string pass = extractJsonString(req.body, "password");
        auto it = bank.employeeCredentials.find(emp);
        if (it != bank.employeeCredentials.end() && it->second == pass) {
            res.set_content("{\"ok\":true,\"message\":\"Employee login successful!\"}", "application/json");
        } else {
            res.status = 401;
            res.set_content("{\"ok\":false,\"message\":\"Invalid Employee ID or Password!\"}", "application/json");
        }
    });

    svr.Post("/api/accounts", [&](const httplib::Request& req, httplib::Response& res) {
        string acc = cleanField(extractJsonString(req.body, "account_number"));
        string name = cleanField(extractJsonString(req.body, "name"));
        string dob = cleanField(extractJsonString(req.body, "dob"));
        string age = cleanField(extractJsonString(req.body, "age"));
        string addr = cleanField(extractJsonString(req.body, "address"));
        string phone = cleanField(extractJsonString(req.body, "phone"));
        string bal = to_string(max(0.0, extractJsonNumber(req.body, "balance", 0.0)));
        string type = cleanField(extractJsonString(req.body, "acc_type"));
        string pass = extractJsonString(req.body, "password");

        if (acc.empty() || name.empty() || pass.empty()) {
            res.status = 400;
            res.set_content("{\"ok\":false,\"message\":\"Account number, name, and password are required.\"}", "application/json");
            return;
        }
        if (bank.search(bank.root, acc) != nullptr || bank.accountCredentials.count(acc)) {
            res.status = 409;
            res.set_content("{\"ok\":false,\"message\":\"Account No. matches an existing account!\"}", "application/json");
            return;
        }

        time_t now = time(0);
        string dt = trimNewlines(ctime(&now));
        bank.root = bank.insert(bank.root, acc, name, dob, age, addr, phone, bal, type.empty() ? "Saving" : type, dt);
        bank.saveAccountCredential(acc, pass);
        bank.saveAccountsToFile();

        res.set_content("{\"ok\":true,\"message\":\"Account created successfully!\"}", "application/json");
    });

    svr.Post("/api/accounts/update", [&](const httplib::Request& req, httplib::Response& res) {
        string acc = extractJsonString(req.body, "account_number");
        auto* node = bank.search(bank.root, acc);
        if (!node) {
            res.status = 404;
            res.set_content("{\"ok\":false,\"message\":\"Account doesn't exist!\"}", "application/json");
            return;
        }

        string name = cleanField(extractJsonString(req.body, "name"));
        string dob = cleanField(extractJsonString(req.body, "dob"));
        string age = cleanField(extractJsonString(req.body, "age"));
        string addr = cleanField(extractJsonString(req.body, "address"));
        string phone = cleanField(extractJsonString(req.body, "phone"));

        if (!name.empty()) node->name = name;
        if (!dob.empty()) node->dob = dob;
        if (!age.empty()) node->age = age;
        if (!addr.empty()) node->address = addr;
        if (!phone.empty()) node->phone = phone;

        bank.saveAccountsToFile();
        res.set_content("{\"ok\":true,\"message\":\"Account updated successfully!\"}", "application/json");
    });

    svr.Post("/api/transactions/deposit-withdraw", [&](const httplib::Request& req, httplib::Response& res) {
        string acc = extractJsonString(req.body, "account_number");
        string action = extractJsonString(req.body, "action");
        double amount = extractJsonNumber(req.body, "amount", -1.0);

        auto* node = bank.search(bank.root, acc);
        if (!node) {
            res.status = 404;
            res.set_content("{\"ok\":false,\"message\":\"Account doesn't exist!\"}", "application/json");
            return;
        }
        if (amount <= 0.0) {
            res.status = 400;
            res.set_content("{\"ok\":false,\"message\":\"Amount must be greater than 0.\"}", "application/json");
            return;
        }

        double cur = 0.0;
        try { cur = stod(node->balance); } catch (...) { cur = 0.0; }

        time_t now = time(0);
        node->last_transaction = trimNewlines(ctime(&now));

        if (action == "deposit") {
            cur += amount;
            node->balance = to_string(cur);
            string tx = "Deposit: +Rs " + to_string(amount) + " to " + acc;
            bank.transactionHistory.push_back(tx);
            bank.recentTransactions.push(tx);
            bank.saveAccountsToFile();
            res.set_content("{\"ok\":true,\"message\":\"Deposit successful!\",\"balance\":\"" + jsonEscape(node->balance) + "\"}", "application/json");
        } else if (action == "withdraw") {
            if (amount > cur) {
                res.status = 400;
                res.set_content("{\"ok\":false,\"message\":\"Insufficient Balance!\"}", "application/json");
                return;
            }
            cur -= amount;
            node->balance = to_string(cur);
            string tx = "Withdrawal: -Rs " + to_string(amount) + " from " + acc;
            bank.transactionHistory.push_back(tx);
            bank.recentTransactions.push(tx);
            bank.saveAccountsToFile();
            res.set_content("{\"ok\":true,\"message\":\"Withdrawal successful!\",\"balance\":\"" + jsonEscape(node->balance) + "\"}", "application/json");
        } else {
            res.status = 400;
            res.set_content("{\"ok\":false,\"message\":\"Invalid action.\"}", "application/json");
        }
    });

    svr.Post("/api/transactions/transfer", [&](const httplib::Request& req, httplib::Response& res) {
        string fromAcc = extractJsonString(req.body, "from_acc");
        string toAcc = extractJsonString(req.body, "to_acc");
        double amount = extractJsonNumber(req.body, "amount", -1.0);

        if (fromAcc == toAcc || amount <= 0.0) {
            res.status = 400;
            res.set_content("{\"ok\":false,\"message\":\"Invalid transfer accounts or amount.\"}", "application/json");
            return;
        }

        auto* src = bank.search(bank.root, fromAcc);
        auto* dst = bank.search(bank.root, toAcc);
        if (!src) {
            res.status = 404;
            res.set_content("{\"ok\":false,\"message\":\"Your account doesn't exist!\"}", "application/json");
            return;
        }
        if (!dst) {
            res.status = 404;
            res.set_content("{\"ok\":false,\"message\":\"Recipient account doesn't exist!\"}", "application/json");
            return;
        }

        double srcBal = 0.0, dstBal = 0.0;
        try { srcBal = stod(src->balance); } catch (...) {}
        try { dstBal = stod(dst->balance); } catch (...) {}

        if (amount > srcBal) {
            res.status = 400;
            res.set_content("{\"ok\":false,\"message\":\"Insufficient Balance!\"}", "application/json");
            return;
        }

        time_t now = time(0);
        string dt = trimNewlines(ctime(&now));
        src->balance = to_string(srcBal - amount);
        dst->balance = to_string(dstBal + amount);
        src->last_transaction = dt;
        dst->last_transaction = dt;

        string tx = "Transfer: Rs " + to_string(amount) + " from " + fromAcc + " to " + toAcc;
        bank.transactionHistory.push_back(tx);
        bank.recentTransactions.push(tx);
        bank.saveAccountsToFile();

        res.set_content("{\"ok\":true,\"message\":\"Transfer successful!\",\"balance\":\"" + jsonEscape(src->balance) + "\"}", "application/json");
    });

    svr.Post("/api/service-queue", [&](const httplib::Request& req, httplib::Response& res) {
        string acc = extractJsonString(req.body, "account_number");
        string type = cleanField(extractJsonString(req.body, "service_type"));
        string desc = cleanField(extractJsonString(req.body, "description"));
        auto* node = bank.search(bank.root, acc);
        if (!node) {
            res.status = 404;
            res.set_content("{\"ok\":false,\"message\":\"Account doesn't exist!\"}", "application/json");
            return;
        }
        bank.serviceQueue.push(acc + " - " + node->name + " - " + type + ": " + desc);
        res.set_content("{\"ok\":true,\"message\":\"Service request queued!\",\"position\":" + to_string(bank.serviceQueue.size()) + "}", "application/json");
    });

    svr.Post("/api/service-queue/process", [&](const httplib::Request&, httplib::Response& res) {
        if (bank.serviceQueue.empty()) {
            res.set_content("{\"ok\":true,\"message\":\"No pending service requests.\"}", "application/json");
            return;
        }
        string item = bank.serviceQueue.front();
        bank.serviceQueue.pop();
        res.set_content("{\"ok\":true,\"message\":\"Processed: " + jsonEscape(item) + "\"}", "application/json");
    });

    svr.Post("/api/employees", [&](const httplib::Request& req, httplib::Response& res) {
        string emp = cleanField(extractJsonString(req.body, "emp_id"));
        string pass = extractJsonString(req.body, "password");
        if (emp.empty() || pass.empty()) {
            res.status = 400;
            res.set_content("{\"ok\":false,\"message\":\"Employee ID and password are required.\"}", "application/json");
            return;
        }
        if (bank.employeeCredentials.count(emp)) {
            res.status = 409;
            res.set_content("{\"ok\":false,\"message\":\"Employee ID already exists!\"}", "application/json");
            return;
        }
        bank.employeeCredentials[emp] = pass;
        bank.saveEmployeeCredentials();
        res.set_content("{\"ok\":true,\"message\":\"Employee account created!\"}", "application/json");
    });

    cout << "SBI Bank C++ server running at http://localhost:8080\n";
    svr.listen("0.0.0.0", 8080);
    return 0;
}
