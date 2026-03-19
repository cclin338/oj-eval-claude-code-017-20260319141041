#include <iostream>
#include <string>
#include <cstring>
#include <cstdlib>
#include <ctime>
#include <fstream>
#include <sys/stat.h>
#include <unistd.h>

using namespace std;

const int MAX_USERS = 10000;
const int MAX_TRAINS = 1000;
const int MAX_STATIONS = 100;
const int MAX_ORDERS = 100000;
const int MAX_TICKETS = 100000;

// User structure
struct User {
    char username[21];
    char password[31];
    char name[16];  // 5 Chinese chars * 3 bytes + 1
    char mailAddr[31];
    int privilege;
    bool online;
};

// Station structure
struct Station {
    char name[31];  // 10 Chinese chars * 3 bytes + 1
    int arriveTime;  // minutes from start
    int leaveTime;   // minutes from start
    int price;       // cumulative price from start
    int seat;        // available seats to next station
};

// Train structure
struct Train {
    char trainID[21];
    int stationNum;
    Station stations[MAX_STATIONS];
    int seatNum;
    char startTime[6];  // hh:mm\0
    int travelTimes[MAX_STATIONS - 1];
    int stopoverTimes[MAX_STATIONS - 2];
    char saleDateStart[6];  // mm-dd\0
    char saleDateEnd[6];    // mm-dd\0
    char type;  // single letter
    bool released;
};

// Order structure
struct Order {
    char username[21];
    char trainID[21];
    char fromStation[31];
    char toStation[31];
    char date[6];  // mm-dd\0
    char leavingTime[13];  // mm-dd hh:mm\0
    char arrivingTime[13]; // mm-dd hh:mm\0
    int price;
    int num;
    int status;  // 0: success, 1: pending, 2: refunded
    time_t timestamp;
};

// Global data
User users[MAX_USERS];
int userCount = 0;
Train trains[MAX_TRAINS];
int trainCount = 0;
Order orders[MAX_ORDERS];
int orderCount = 0;

// File names
const char* USER_FILE = "users.dat";
const char* TRAIN_FILE = "trains.dat";
const char* ORDER_FILE = "orders.dat";

// Helper functions
int stringToInt(const char* str) {
    int result = 0;
    int i = 0;
    while (str[i]) {
        result = result * 10 + (str[i] - '0');
        i++;
    }
    return result;
}

double stringToDouble(const char* str) {
    double result = 0.0;
    double decimal = 0.1;
    bool afterDot = false;
    int i = 0;

    while (str[i]) {
        if (str[i] == '.') {
            afterDot = true;
        } else if (afterDot) {
            result += (str[i] - '0') * decimal;
            decimal /= 10;
        } else {
            result = result * 10 + (str[i] - '0');
        }
        i++;
    }
    return result;
}

int dateToDays(const char* date) {
    int month = stringToInt(date);
    int day = stringToInt(date + 3);

    int daysInMonth[] = {0, 31, 28, 31, 30, 31, 30, 31, 31, 30, 31, 30, 31};
    int days = 0;
    for (int i = 1; i < month; i++) {
        days += daysInMonth[i];
    }
    days += day;
    return days;
}

int timeToMinutes(const char* time) {
    int hour = stringToInt(time);
    int minute = stringToInt(time + 3);
    return hour * 60 + minute;
}

void minutesToTime(int minutes, char* result) {
    int hour = minutes / 60;
    int minute = minutes % 60;
    sprintf(result, "%02d:%02d", hour, minute);
}

void addDaysToDate(const char* date, int daysToAdd, char* result) {
    int month = stringToInt(date);
    int day = stringToInt(date + 3);

    int daysInMonth[] = {0, 31, 28, 31, 30, 31, 30, 31, 31, 30, 31, 30, 31};

    day += daysToAdd;
    while (day > daysInMonth[month]) {
        day -= daysInMonth[month];
        month++;
    }

    sprintf(result, "%02d-%02d", month, day);
}

// Load data from files
void loadData() {
    // Load users
    ifstream userFile(USER_FILE, ios::binary);
    if (userFile.is_open()) {
        userFile.read((char*)&userCount, sizeof(userCount));
        userFile.read((char*)users, sizeof(User) * userCount);
        userFile.close();
    }

    // Load trains
    ifstream trainFile(TRAIN_FILE, ios::binary);
    if (trainFile.is_open()) {
        trainFile.read((char*)&trainCount, sizeof(trainCount));
        trainFile.read((char*)trains, sizeof(Train) * trainCount);
        trainFile.close();
    }

    // Load orders
    ifstream orderFile(ORDER_FILE, ios::binary);
    if (orderFile.is_open()) {
        orderFile.read((char*)&orderCount, sizeof(orderCount));
        orderFile.read((char*)orders, sizeof(Order) * orderCount);
        orderFile.close();
    }
}

// Save data to files
void saveData() {
    // Save users
    ofstream userFile(USER_FILE, ios::binary);
    if (userFile.is_open()) {
        userFile.write((char*)&userCount, sizeof(userCount));
        userFile.write((char*)users, sizeof(User) * userCount);
        userFile.close();
    }

    // Save trains
    ofstream trainFile(TRAIN_FILE, ios::binary);
    if (trainFile.is_open()) {
        trainFile.write((char*)&trainCount, sizeof(trainCount));
        trainFile.write((char*)trains, sizeof(Train) * trainCount);
        trainFile.close();
    }

    // Save orders
    ofstream orderFile(ORDER_FILE, ios::binary);
    if (orderFile.is_open()) {
        orderFile.write((char*)&orderCount, sizeof(orderCount));
        orderFile.write((char*)orders, sizeof(Order) * orderCount);
        orderFile.close();
    }
}

// Parse command and extract parameters
void parseCommand(const string& input, string& command, char params[][100], int& paramCount) {
    paramCount = 0;
    int pos = input.find(' ');

    if (pos == string::npos) {
        command = input;
        return;
    }

    command = input.substr(0, pos);

    int start = pos + 1;
    while (start < input.length()) {
        pos = input.find(' ', start);

        if (pos == string::npos) {
            // Last parameter
            string param = input.substr(start);
            strcpy(params[paramCount], param.c_str());
            paramCount++;
            break;
        }

        string param = input.substr(start, pos - start);
        strcpy(params[paramCount], param.c_str());
        paramCount++;
        start = pos + 1;
    }
}

// Find user by username
int findUser(const char* username) {
    for (int i = 0; i < userCount; i++) {
        if (strcmp(users[i].username, username) == 0) {
            return i;
        }
    }
    return -1;
}

// Find train by trainID
int findTrain(const char* trainID) {
    for (int i = 0; i < trainCount; i++) {
        if (strcmp(trains[i].trainID, trainID) == 0) {
            return i;
        }
    }
    return -1;
}

// Command implementations
int add_user(char params[][100], int paramCount) {
    if (paramCount != 11) return -1;

    // Parse parameters
    char creator[21], username[21], password[31], name[16], mailAddr[31];
    int privilege;

    // Extract values from parameters
    if (strcmp(params[0], "-c") != 0 || strcmp(params[2], "-u") != 0 ||
        strcmp(params[4], "-p") != 0 || strcmp(params[6], "-n") != 0 ||
        strcmp(params[8], "-m") != 0 || strcmp(params[10], "-g") != 0) {
        return -1;
    }

    strcpy(creator, params[1]);
    strcpy(username, params[3]);
    strcpy(password, params[5]);
    strcpy(name, params[7]);
    strcpy(mailAddr, params[9]);
    privilege = stringToInt(params[11]);

    // Check if first user
    if (userCount == 0) {
        // Create first user with privilege 10
        strcpy(users[0].username, username);
        strcpy(users[0].password, password);
        strcpy(users[0].name, name);
        strcpy(users[0].mailAddr, mailAddr);
        users[0].privilege = 10;
        users[0].online = false;
        userCount++;
        saveData();
        return 0;
    }

    // Check permissions
    int creatorIndex = findUser(creator);
    if (creatorIndex == -1 || !users[creatorIndex].online) return -1;
    if (users[creatorIndex].privilege <= privilege) return -1;

    // Check if username exists
    if (findUser(username) != -1) return -1;

    // Add user
    strcpy(users[userCount].username, username);
    strcpy(users[userCount].password, password);
    strcpy(users[userCount].name, name);
    strcpy(users[userCount].mailAddr, mailAddr);
    users[userCount].privilege = privilege;
    users[userCount].online = false;
    userCount++;
    saveData();

    return 0;
}

int login(char params[][100], int paramCount) {
    if (paramCount != 3) return -1;

    if (strcmp(params[0], "-u") != 0 || strcmp(params[2], "-p") != 0) return -1;

    char username[21], password[31];
    strcpy(username, params[1]);
    strcpy(password, params[3]);

    int userIndex = findUser(username);
    if (userIndex == -1) return -1;
    if (users[userIndex].online) return -1;
    if (strcmp(users[userIndex].password, password) != 0) return -1;

    users[userIndex].online = true;
    saveData();
    return 0;
}

int logout(char params[][100], int paramCount) {
    if (paramCount != 1) return -1;

    if (strcmp(params[0], "-u") != 0) return -1;

    char username[21];
    strcpy(username, params[1]);

    int userIndex = findUser(username);
    if (userIndex == -1) return -1;
    if (!users[userIndex].online) return -1;

    users[userIndex].online = false;
    saveData();
    return 0;
}

int query_profile(char params[][100], int paramCount) {
    if (paramCount != 3) return -1;

    if (strcmp(params[0], "-c") != 0 || strcmp(params[2], "-u") != 0) return -1;

    char querier[21], target[21];
    strcpy(querier, params[1]);
    strcpy(target, params[3]);

    int querierIndex = findUser(querier);
    int targetIndex = findUser(target);

    if (querierIndex == -1 || targetIndex == -1) return -1;
    if (!users[querierIndex].online) return -1;
    if (users[querierIndex].privilege <= users[targetIndex].privilege && querierIndex != targetIndex) return -1;

    cout << users[targetIndex].username << " "
         << users[targetIndex].name << " "
         << users[targetIndex].mailAddr << " "
         << users[targetIndex].privilege << endl;

    return 0;
}

// Main program
int main() {
    // Load existing data
    loadData();

    string input;
    while (getline(cin, input)) {
        if (input.empty()) continue;

        string command;
        char params[20][100];
        int paramCount = 0;

        parseCommand(input, command, params, paramCount);

        int result = -1;

        if (command == "add_user") {
            result = add_user(params, paramCount);
        } else if (command == "login") {
            result = login(params, paramCount);
        } else if (command == "logout") {
            result = logout(params, paramCount);
        } else if (command == "query_profile") {
            result = query_profile(params, paramCount);
        } else if (command == "exit") {
            cout << "bye" << endl;
            break;
        } else if (command == "clean") {
            // Remove all data files
            remove(USER_FILE);
            remove(TRAIN_FILE);
            remove(ORDER_FILE);
            userCount = 0;
            trainCount = 0;
            orderCount = 0;
            result = 0;
        }

        if (result != 0 && command != "exit") {
            cout << result << endl;
        }
    }

    return 0;
}