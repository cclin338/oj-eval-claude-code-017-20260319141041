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
    char arriveTime[13];  // mm-dd hh:mm\0
    char leaveTime[13];   // mm-dd hh:mm\0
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

// Split string by delimiter
int splitString(const char* str, char delimiter, char result[][100]) {
    int count = 0;
    int start = 0;
    int i = 0;

    while (str[i]) {
        if (str[i] == delimiter) {
            strncpy(result[count], str + start, i - start);
            result[count][i - start] = '\0';
            count++;
            start = i + 1;
        }
        i++;
    }

    // Copy last part
    strcpy(result[count], str + start);
    count++;

    return count;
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
    // Check if first user
    if (userCount == 0) {
        // First user - ignore -c and -g, set privilege to 10
        // Expected format: add_user -u <username> -p <password> -n <name> -m <mail>
        if (paramCount != 7) return -1;

        // Extract required parameters
        char username[21], password[31], name[16], mailAddr[31];

        if (strcmp(params[0], "-u") != 0 || strcmp(params[2], "-p") != 0 ||
            strcmp(params[4], "-n") != 0 || strcmp(params[6], "-m") != 0) {
            return -1;
        }

        strcpy(username, params[1]);
        strcpy(password, params[3]);
        strcpy(name, params[5]);
        strcpy(mailAddr, params[7]);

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

    // Subsequent users - full parameter check
    if (paramCount != 11) return -1;

    // Extract all parameters
    char creator[21], username[21], password[31], name[16], mailAddr[31];
    int privilege;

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

int modify_profile(char params[][100], int paramCount) {
    if (paramCount < 3) return -1;

    if (strcmp(params[0], "-c") != 0 || strcmp(params[2], "-u") != 0) return -1;

    char modifier[21], target[21];
    strcpy(modifier, params[1]);
    strcpy(target, params[3]);

    int modifierIndex = findUser(modifier);
    int targetIndex = findUser(target);

    if (modifierIndex == -1 || targetIndex == -1) return -1;
    if (!users[modifierIndex].online) return -1;
    if (users[modifierIndex].privilege <= users[targetIndex].privilege && modifierIndex != targetIndex) return -1;

    // Parse optional parameters
    for (int i = 4; i < paramCount - 1; i += 2) {
        if (strcmp(params[i], "-p") == 0) {
            if (strlen(params[i + 1]) < 6 || strlen(params[i + 1]) > 30) return -1;
            strcpy(users[targetIndex].password, params[i + 1]);
        } else if (strcmp(params[i], "-n") == 0) {
            strcpy(users[targetIndex].name, params[i + 1]);
        } else if (strcmp(params[i], "-m") == 0) {
            strcpy(users[targetIndex].mailAddr, params[i + 1]);
        } else if (strcmp(params[i], "-g") == 0) {
            int newPrivilege = stringToInt(params[i + 1]);
            if (newPrivilege >= users[modifierIndex].privilege) return -1;
            users[targetIndex].privilege = newPrivilege;
        }
    }

    cout << users[targetIndex].username << " "
         << users[targetIndex].name << " "
         << users[targetIndex].mailAddr << " "
         << users[targetIndex].privilege << endl;

    saveData();
    return 0;
}

int add_train(char params[][100], int paramCount) {
    if (paramCount != 19) return -1;  // 9 pairs + command

    // Check parameter order
    if (strcmp(params[0], "-i") != 0) return -1;
    if (strcmp(params[2], "-n") != 0) return -1;
    if (strcmp(params[4], "-m") != 0) return -1;
    if (strcmp(params[6], "-s") != 0) return -1;
    if (strcmp(params[8], "-p") != 0) return -1;
    if (strcmp(params[10], "-x") != 0) return -1;
    if (strcmp(params[12], "-t") != 0) return -1;
    if (strcmp(params[14], "-o") != 0) return -1;
    if (strcmp(params[16], "-d") != 0) return -1;
    if (strcmp(params[18], "-y") != 0) return -1;

    // Check if trainID exists
    if (findTrain(params[1]) != -1) return -1;

    // Parse stations
    char stations[MAX_STATIONS][100];
    int stationNum = stringToInt(params[3]);
    int stationCount = splitString(params[7], '|', stations);
    if (stationCount != stationNum) return -1;

    // Parse prices
    char prices[MAX_STATIONS][100];
    int priceCount = splitString(params[9], '|', prices);
    if (priceCount != stationNum - 1) return -1;

    // Parse travel times
    char travelTimes[MAX_STATIONS][100];
    int travelCount = splitString(params[13], '|', travelTimes);
    if (travelCount != stationNum - 1) return -1;

    // Parse stopover times (or underscore for 2 stations)
    char stopoverTimes[MAX_STATIONS][100];
    int stopoverCount = 0;
    if (strcmp(params[15], "_") != 0) {
        stopoverCount = splitString(params[15], '|', stopoverTimes);
        if (stopoverCount != stationNum - 2) return -1;
    }

    // Parse sale dates
    char saleDates[2][100];
    int saleCount = splitString(params[17], '|', saleDates);
    if (saleCount != 2) return -1;

    // Create train
    strcpy(trains[trainCount].trainID, params[1]);
    trains[trainCount].stationNum = stationNum;
    trains[trainCount].seatNum = stringToInt(params[5]);
    strcpy(trains[trainCount].startTime, params[11]);
    strcpy(trains[trainCount].saleDateStart, saleDates[0]);
    strcpy(trains[trainCount].saleDateEnd, saleDates[1]);
    trains[trainCount].type = params[19][0];
    trains[trainCount].released = false;

    // Fill stations
    for (int i = 0; i < stationNum; i++) {
        strcpy(trains[trainCount].stations[i].name, stations[i]);
        trains[trainCount].stations[i].price = (i == 0) ? 0 : stringToInt(prices[i - 1]);
        for (int j = 0; j < i; j++) {
            trains[trainCount].stations[i].price += stringToInt(prices[j]);
        }
        trains[trainCount].stations[i].seat = trains[trainCount].seatNum;

        // Calculate arrival and departure times
        if (i == 0) {
            // Starting station
            strcpy(trains[trainCount].stations[i].arriveTime, "xx-xx xx:xx");
            strcpy(trains[trainCount].stations[i].leaveTime, params[11]);
        } else if (i == stationNum - 1) {
            // Terminal station
            int totalMinutes = timeToMinutes(trains[trainCount].stations[i-1].leaveTime) +
                             stringToInt(travelTimes[i-1]);
            char timeStr[6];
            minutesToTime(totalMinutes, timeStr);
            addDaysToDate(saleDates[0], totalMinutes / (24 * 60), trains[trainCount].stations[i].arriveTime);
            strcat(trains[trainCount].stations[i].arriveTime, " ");
            strcat(trains[trainCount].stations[i].arriveTime, timeStr);
            strcpy(trains[trainCount].stations[i].leaveTime, "xx-xx xx:xx");
        } else {
            // Intermediate stations
            int arriveMinutes = timeToMinutes(trains[trainCount].stations[i-1].leaveTime) +
                              stringToInt(travelTimes[i-1]);
            char arriveTimeStr[6];
            minutesToTime(arriveMinutes, arriveTimeStr);

            int leaveMinutes = arriveMinutes + stringToInt(stopoverTimes[i-1]);
            char leaveTimeStr[6];
            minutesToTime(leaveMinutes, leaveTimeStr);

            addDaysToDate(saleDates[0], arriveMinutes / (24 * 60), trains[trainCount].stations[i].arriveTime);
            strcat(trains[trainCount].stations[i].arriveTime, " ");
            strcat(trains[trainCount].stations[i].arriveTime, arriveTimeStr);

            addDaysToDate(saleDates[0], leaveMinutes / (24 * 60), trains[trainCount].stations[i].leaveTime);
            strcat(trains[trainCount].stations[i].leaveTime, " ");
            strcat(trains[trainCount].stations[i].leaveTime, leaveTimeStr);
        }
    }

    // Store travel times and stopover times
    for (int i = 0; i < stationNum - 1; i++) {
        trains[trainCount].travelTimes[i] = stringToInt(travelTimes[i]);
    }
    for (int i = 0; i < stationNum - 2; i++) {
        trains[trainCount].stopoverTimes[i] = stringToInt(stopoverTimes[i]);
    }

    trainCount++;
    saveData();
    return 0;
}

int release_train(char params[][100], int paramCount) {
    if (paramCount != 1) return -1;

    if (strcmp(params[0], "-i") != 0) return -1;

    int trainIndex = findTrain(params[1]);
    if (trainIndex == -1) return -1;

    trains[trainIndex].released = true;
    saveData();
    return 0;
}

// Find station index in train
int findStationInTrain(int trainIndex, const char* stationName) {
    for (int i = 0; i < trains[trainIndex].stationNum; i++) {
        if (strcmp(trains[trainIndex].stations[i].name, stationName) == 0) {
            return i;
        }
    }
    return -1;
}

int buy_ticket(char params[][100], int paramCount) {
    if (paramCount < 11 || paramCount > 13) return -1;

    if (strcmp(params[0], "-u") != 0 ||
        strcmp(params[2], "-i") != 0 ||
        strcmp(params[4], "-d") != 0 ||
        strcmp(params[6], "-n") != 0 ||
        strcmp(params[8], "-f") != 0 ||
        strcmp(params[10], "-t") != 0) return -1;

    char username[21], trainID[21], date[6], fromStation[31], toStation[31];
    int numTickets;
    bool queueEnabled = false;

    strcpy(username, params[1]);
    strcpy(trainID, params[3]);
    strcpy(date, params[5]);
    numTickets = stringToInt(params[7]);
    strcpy(fromStation, params[9]);
    strcpy(toStation, params[11]);

    if (paramCount == 13) {
        if (strcmp(params[12], "-q") != 0) return -1;
        queueEnabled = (strcmp(params[13], "true") == 0);
    }

    // Validate number of tickets
    if (numTickets <= 0 || numTickets > MAX_TICKETS) return -1;

    // Check user login
    int userIndex = findUser(username);
    if (userIndex == -1 || !users[userIndex].online) return -1;

    // Find train
    int trainIndex = findTrain(trainID);
    if (trainIndex == -1) return -1;

    if (!trains[trainIndex].released) return -1;

    // Check date validity
    int queryDate = dateToDays(date);
    int saleStart = dateToDays(trains[trainIndex].saleDateStart);
    int saleEnd = dateToDays(trains[trainIndex].saleDateEnd);

    if (queryDate < saleStart || queryDate > saleEnd) return -1;

    // Find stations
    int fromIndex = findStationInTrain(trainIndex, fromStation);
    int toIndex = findStationInTrain(trainIndex, toStation);

    if (fromIndex == -1 || toIndex == -1 || fromIndex >= toIndex) return -1;

    // Check seat availability
    int minSeats = trains[trainIndex].seatNum;
    for (int i = fromIndex; i < toIndex; i++) {
        if (trains[trainIndex].stations[i].seat < minSeats) {
            minSeats = trains[trainIndex].stations[i].seat;
        }
    }

    if (minSeats < numTickets) {
        if (!queueEnabled) return -1;

        // Add to waiting queue
        orders[orderCount].timestamp = time(nullptr);
        strcpy(orders[orderCount].username, username);
        strcpy(orders[orderCount].trainID, trainID);
        strcpy(orders[orderCount].date, date);
        strcpy(orders[orderCount].fromStation, fromStation);
        strcpy(orders[orderCount].toStation, toStation);
        orders[orderCount].num = numTickets;
        orders[orderCount].status = 1; // pending

        // Calculate price
        int price = trains[trainIndex].stations[toIndex].price - trains[trainIndex].stations[fromIndex].price;
        orders[orderCount].price = price * numTickets;

        // Calculate leaving and arriving times
        // Calculate actual travel date
        int dayOffset = queryDate - saleStart;
        int startMinutes = timeToMinutes(trains[trainIndex].startTime);
        int departMinutes = startMinutes;

        // Add travel time to departure station
        for (int i = 0; i < fromIndex; i++) {
            departMinutes += trains[trainIndex].travelTimes[i];
            if (i < fromIndex - 1) {
                departMinutes += trains[trainIndex].stopoverTimes[i];
            }
        }

        int departDayOffset = departMinutes / (24 * 60);
        departMinutes %= (24 * 60);

        char departTimeStr[6];
        minutesToTime(departMinutes, departTimeStr);
        strcpy(orders[orderCount].leavingTime, date);
        strcat(orders[orderCount].leavingTime, " ");
        strcat(orders[orderCount].leavingTime, departTimeStr);

        int arriveMinutes = departMinutes;
        for (int i = fromIndex; i < toIndex; i++) {
            arriveMinutes += trains[trainIndex].travelTimes[i];
        }

        int arriveDayOffset = departDayOffset + arriveMinutes / (24 * 60);
        arriveMinutes %= (24 * 60);

        char arriveTimeStr[6];
        minutesToTime(arriveMinutes, arriveTimeStr);
        addDaysToDate(date, arriveDayOffset, orders[orderCount].arrivingTime);
        strcat(orders[orderCount].arrivingTime, " ");
        strcat(orders[orderCount].arrivingTime, arriveTimeStr);

        orderCount++;
        saveData();

        cout << "queue" << endl;
        return 0;
    }

    // Book tickets
    for (int i = fromIndex; i < toIndex; i++) {
        trains[trainIndex].stations[i].seat -= numTickets;
    }

    // Create order
    orders[orderCount].timestamp = time(nullptr);
    strcpy(orders[orderCount].username, username);
    strcpy(orders[orderCount].trainID, trainID);
    strcpy(orders[orderCount].date, date);
    strcpy(orders[orderCount].fromStation, fromStation);
    strcpy(orders[orderCount].toStation, toStation);
    orders[orderCount].num = numTickets;
    orders[orderCount].status = 0; // success

    // Calculate price
    int price = trains[trainIndex].stations[toIndex].price - trains[trainIndex].stations[fromIndex].price;
    orders[orderCount].price = price * numTickets;

    // Calculate leaving and arriving times (same logic as above)
    int dayOffset = queryDate - saleStart;
    int startMinutes = timeToMinutes(trains[trainIndex].startTime);
    int departMinutes = startMinutes;

    for (int i = 0; i < fromIndex; i++) {
        departMinutes += trains[trainIndex].travelTimes[i];
        if (i < fromIndex - 1) {
            departMinutes += trains[trainIndex].stopoverTimes[i];
        }
    }

    int departDayOffset = departMinutes / (24 * 60);
    departMinutes %= (24 * 60);

    char departTimeStr[6];
    minutesToTime(departMinutes, departTimeStr);
    strcpy(orders[orderCount].leavingTime, date);
    strcat(orders[orderCount].leavingTime, " ");
    strcat(orders[orderCount].leavingTime, departTimeStr);

    int arriveMinutes = departMinutes;
    for (int i = fromIndex; i < toIndex; i++) {
        arriveMinutes += trains[trainIndex].travelTimes[i];
    }

    int arriveDayOffset = departDayOffset + arriveMinutes / (24 * 60);
    arriveMinutes %= (24 * 60);

    char arriveTimeStr[6];
    minutesToTime(arriveMinutes, arriveTimeStr);
    addDaysToDate(date, arriveDayOffset, orders[orderCount].arrivingTime);
    strcat(orders[orderCount].arrivingTime, " ");
    strcat(orders[orderCount].arrivingTime, arriveTimeStr);

    int totalPrice = orders[orderCount].price;
    orderCount++;
    saveData();

    cout << totalPrice << endl;

    // Process waiting queue
    for (int o = 0; o < orderCount; o++) {
        if (orders[o].status != 1) continue;  // Skip non-pending orders

        int pendingTrainIndex = findTrain(orders[o].trainID);
        if (pendingTrainIndex == -1) continue;

        int pendingFromIndex = findStationInTrain(pendingTrainIndex, orders[o].fromStation);
        int pendingToIndex = findStationInTrain(pendingTrainIndex, orders[o].toStation);

        if (pendingFromIndex == -1 || pendingToIndex == -1) continue;

        // Check seat availability
        int minSeats = trains[pendingTrainIndex].seatNum;
        for (int i = pendingFromIndex; i < pendingToIndex; i++) {
            if (trains[pendingTrainIndex].stations[i].seat < minSeats) {
                minSeats = trains[pendingTrainIndex].stations[i].seat;
            }
        }

        if (minSeats >= orders[o].num) {
            // Fulfill pending order
            for (int i = pendingFromIndex; i < pendingToIndex; i++) {
                trains[pendingTrainIndex].stations[i].seat -= orders[o].num;
            }
            orders[o].status = 0; // success
        }
    }
    saveData();

    return 0;
}

int query_order(char params[][100], int paramCount) {
    if (paramCount != 1) return -1;

    if (strcmp(params[0], "-u") != 0) return -1;

    char username[21];
    strcpy(username, params[1]);

    int userIndex = findUser(username);
    if (userIndex == -1 || !users[userIndex].online) return -1;

    // Count user's orders
    int userOrderCount = 0;
    for (int i = 0; i < orderCount; i++) {
        if (strcmp(orders[i].username, username) == 0) {
            userOrderCount++;
        }
    }

    cout << userOrderCount << endl;

    // Output orders in reverse order (newest first)
    for (int i = orderCount - 1; i >= 0; i--) {
        if (strcmp(orders[i].username, username) != 0) continue;

        const char* statusStr = "";
        switch (orders[i].status) {
            case 0: statusStr = "[success]"; break;
            case 1: statusStr = "[pending]"; break;
            case 2: statusStr = "[refunded]"; break;
        }

        cout << statusStr << " "
             << orders[i].trainID << " "
             << orders[i].fromStation << " "
             << orders[i].leavingTime << " -> "
             << orders[i].toStation << " "
             << orders[i].arrivingTime << " "
             << orders[i].price << " "
             << orders[i].num << endl;
    }

    return 0;
}

int refund_ticket(char params[][100], int paramCount) {
    if (paramCount < 1 || paramCount > 3) return -1;

    if (strcmp(params[0], "-u") != 0) return -1;

    char username[21];
    strcpy(username, params[1]);

    int refundIndex = 0;  // Default refund the newest order
    if (paramCount == 3) {
        if (strcmp(params[2], "-n") != 0) return -1;
        refundIndex = stringToInt(params[3]) - 1;  // Convert to 0-based
    }

    int userIndex = findUser(username);
    if (userIndex == -1 || !users[userIndex].online) return -1;

    // Find the order to refund (count backwards)
    int currentIndex = -1;
    int orderPosition = 0;

    for (int i = orderCount - 1; i >= 0; i--) {
        if (strcmp(orders[i].username, username) == 0) {
            if (orderPosition == refundIndex) {
                currentIndex = i;
                break;
            }
            orderPosition++;
        }
    }

    if (currentIndex == -1) return -1;
    if (orders[currentIndex].status != 0) return -1;  // Can only refund successful orders

    // Update order status
    orders[currentIndex].status = 2; // refunded

    // Restore seats
    int trainIndex = findTrain(orders[currentIndex].trainID);
    if (trainIndex != -1) {
        int fromIndex = findStationInTrain(trainIndex, orders[currentIndex].fromStation);
        int toIndex = findStationInTrain(trainIndex, orders[currentIndex].toStation);

        if (fromIndex != -1 && toIndex != -1) {
            for (int i = fromIndex; i < toIndex; i++) {
                trains[trainIndex].stations[i].seat += orders[currentIndex].num;
            }
        }
    }

    saveData();
    return 0;
}

int query_ticket(char params[][100], int paramCount) {
    if (paramCount < 5 || paramCount > 7) return -1;

    if (strcmp(params[0], "-s") != 0 ||
        strcmp(params[2], "-t") != 0 ||
        strcmp(params[4], "-d") != 0) return -1;

    char fromStation[31], toStation[31], date[6], sortType[10] = "time";
    strcpy(fromStation, params[1]);
    strcpy(toStation, params[3]);
    strcpy(date, params[5]);

    if (paramCount == 7) {
        if (strcmp(params[6], "-p") != 0) return -1;
        strcpy(sortType, params[7]);
    }

    // Collect all valid trains
    struct TicketInfo {
        char trainID[21];
        char fromStation[31];
        char toStation[31];
        char leavingTime[13];
        char arrivingTime[13];
        int price;
        int seat;
        int totalMinutes;
    };

    TicketInfo tickets[1000];
    int ticketCount = 0;

    // Search through all trains
    for (int t = 0; t < trainCount; t++) {
        if (!trains[t].released) continue;

        // Check date validity
        int queryDate = dateToDays(date);
        int saleStart = dateToDays(trains[t].saleDateStart);
        int saleEnd = dateToDays(trains[t].saleDateEnd);

        if (queryDate < saleStart || queryDate > saleEnd) continue;

        // Find stations
        int fromIndex = findStationInTrain(t, fromStation);
        int toIndex = findStationInTrain(t, toStation);

        if (fromIndex == -1 || toIndex == -1 || fromIndex >= toIndex) continue;

        // Calculate departure and arrival times based on date
        TicketInfo ticket;
        strcpy(ticket.trainID, trains[t].trainID);
        strcpy(ticket.fromStation, fromStation);
        strcpy(ticket.toStation, toStation);

        // Calculate actual travel date
        int startMinutes = timeToMinutes(trains[t].startTime);
        int departMinutes = startMinutes;

        // Add travel time for all previous segments
        for (int i = 0; i < fromIndex; i++) {
            departMinutes += trains[t].travelTimes[i];
            if (i < fromIndex - 1) {
                departMinutes += trains[t].stopoverTimes[i];
            }
        }

        int departDayOffset = departMinutes / (24 * 60);
        departMinutes %= (24 * 60);

        char departTimeStr[6];
        minutesToTime(departMinutes, departTimeStr);
        strcpy(ticket.leavingTime, date);
        strcat(ticket.leavingTime, " ");
        strcat(ticket.leavingTime, departTimeStr);

        // Calculate arrival time
        int arriveMinutes = departMinutes;
        for (int i = fromIndex; i < toIndex; i++) {
            arriveMinutes += trains[t].travelTimes[i];
        }

        int arriveDayOffset = departDayOffset + arriveMinutes / (24 * 60);
        arriveMinutes %= (24 * 60);

        char arriveTimeStr[6];
        minutesToTime(arriveMinutes, arriveTimeStr);
        addDaysToDate(date, arriveDayOffset, ticket.arrivingTime);
        strcat(ticket.arrivingTime, " ");
        strcat(ticket.arrivingTime, arriveTimeStr);

        // Calculate price
        ticket.price = trains[t].stations[toIndex].price - trains[t].stations[fromIndex].price;

        // Find minimum seat availability
        ticket.seat = trains[t].seatNum;
        for (int i = fromIndex; i < toIndex; i++) {
            if (trains[t].stations[i].seat < ticket.seat) {
                ticket.seat = trains[t].stations[i].seat;
            }
        }

        // Calculate total minutes for sorting
        ticket.totalMinutes = (arriveDayOffset - departDayOffset) * 24 * 60 +
                             (arriveMinutes - departMinutes);

        tickets[ticketCount] = ticket;
        ticketCount++;
    }

    // Sort tickets
    for (int i = 0; i < ticketCount - 1; i++) {
        for (int j = i + 1; j < ticketCount; j++) {
            bool shouldSwap = false;

            if (strcmp(sortType, "time") == 0) {
                if (tickets[i].totalMinutes > tickets[j].totalMinutes) {
                    shouldSwap = true;
                } else if (tickets[i].totalMinutes == tickets[j].totalMinutes) {
                    if (strcmp(tickets[i].trainID, tickets[j].trainID) > 0) {
                        shouldSwap = true;
                    }
                }
            } else { // cost
                if (tickets[i].price > tickets[j].price) {
                    shouldSwap = true;
                } else if (tickets[i].price == tickets[j].price) {
                    if (strcmp(tickets[i].trainID, tickets[j].trainID) > 0) {
                        shouldSwap = true;
                    }
                }
            }

            if (shouldSwap) {
                TicketInfo temp = tickets[i];
                tickets[i] = tickets[j];
                tickets[j] = temp;
            }
        }
    }

    // Output results
    cout << ticketCount << endl;
    for (int i = 0; i < ticketCount; i++) {
        cout << tickets[i].trainID << " "
             << tickets[i].fromStation << " "
             << tickets[i].leavingTime << " -> "
             << tickets[i].toStation << " "
             << tickets[i].arrivingTime << " "
             << tickets[i].price << " "
             << tickets[i].seat << endl;
    }

    return 0;
}

int query_transfer(char params[][100], int paramCount) {
    if (paramCount < 5 || paramCount > 7) return 0;  // Return 0 for no transfers

    if (strcmp(params[0], "-s") != 0 ||
        strcmp(params[2], "-t") != 0 ||
        strcmp(params[4], "-d") != 0) return 0;

    char fromStation[31], toStation[31], date[6], sortType[10] = "time";
    strcpy(fromStation, params[1]);
    strcpy(toStation, params[3]);
    strcpy(date, params[5]);

    if (paramCount == 7) {
        if (strcmp(params[6], "-p") != 0) return 0;
        strcpy(sortType, params[7]);
    }

    // Find best transfer
    struct TransferInfo {
        int train1Index;
        int train2Index;
        int transferStation;
        int totalMinutes;
        int totalPrice;
        char transferStationName[31];
    };

    TransferInfo bestTransfer;
    bestTransfer.train1Index = -1;

    // Search for transfers
    for (int t1 = 0; t1 < trainCount; t1++) {
        if (!trains[t1].released) continue;

        // Check date validity for train 1
        int queryDate = dateToDays(date);
        int saleStart1 = dateToDays(trains[t1].saleDateStart);
        int saleEnd1 = dateToDays(trains[t1].saleDateEnd);
        if (queryDate < saleStart1 || queryDate > saleEnd1) continue;

        for (int t2 = 0; t2 < trainCount; t2++) {
            if (t2 == t1 || !trains[t2].released) continue;

            // Check date validity for train 2
            int saleStart2 = dateToDays(trains[t2].saleDateStart);
            int saleEnd2 = dateToDays(trains[t2].saleDateEnd);
            if (queryDate < saleStart2 || queryDate > saleEnd2) continue;

            // Find transfer stations
            for (int s1 = 0; s1 < trains[t1].stationNum; s1++) {
                if (strcmp(trains[t1].stations[s1].name, fromStation) != 0) continue;

                for (int s2 = s1 + 1; s2 < trains[t1].stationNum; s2++) {
                    // Check if this station exists in train 2 and is before the destination
                    int transferIndex = findStationInTrain(t2, trains[t1].stations[s2].name);
                    if (transferIndex == -1) continue;

                    int destIndex = findStationInTrain(t2, toStation);
                    if (destIndex == -1 || transferIndex >= destIndex) continue;

                    // Calculate timing
                    int startMinutes = timeToMinutes(trains[t1].startTime);
                    int departMinutes = startMinutes;

                    // Add travel time to transfer station
                    for (int i = 0; i < s2; i++) {
                        departMinutes += trains[t1].travelTimes[i];
                        if (i < s2 - 1) {
                            departMinutes += trains[t1].stopoverTimes[i];
                        }
                    }

                    int transferArriveMinutes = departMinutes;

                    // Check if train 2 departs after train 1 arrives
                    int train2DepartMinutes = timeToMinutes(trains[t2].startTime);

                    // Add travel time to transfer station in train 2
                    for (int i = 0; i < transferIndex; i++) {
                        train2DepartMinutes += trains[t2].travelTimes[i];
                        if (i < transferIndex - 1) {
                            train2DepartMinutes += trains[t2].stopoverTimes[i];
                        }
                    }

                    if (train2DepartMinutes < transferArriveMinutes) continue;

                    // Calculate total journey time
                    int arrivalMinutes = train2DepartMinutes;
                    for (int i = transferIndex; i < destIndex; i++) {
                        arrivalMinutes += trains[t2].travelTimes[i];
                    }

                    int totalMinutes = arrivalMinutes - startMinutes + (train2DepartMinutes - transferArriveMinutes);
                    int totalPrice = (trains[t1].stations[s2].price - trains[t1].stations[s1].price) +
                                    (trains[t2].stations[destIndex].price - trains[t2].stations[transferIndex].price);

                    // Check if this is better than current best
                    bool isBetter = false;
                    if (bestTransfer.train1Index == -1) {
                        isBetter = true;
                    } else if (strcmp(sortType, "time") == 0) {
                        if (totalMinutes < bestTransfer.totalMinutes) {
                            isBetter = true;
                        }
                    } else { // cost
                        if (totalPrice < bestTransfer.totalPrice) {
                            isBetter = true;
                        }
                    }

                    if (isBetter) {
                        bestTransfer.train1Index = t1;
                        bestTransfer.train2Index = t2;
                        bestTransfer.transferStation = transferIndex;
                        bestTransfer.totalMinutes = totalMinutes;
                        bestTransfer.totalPrice = totalPrice;
                        strcpy(bestTransfer.transferStationName, trains[t1].stations[s2].name);
                    }
                }
            }
        }
    }

    // Output best transfer
    if (bestTransfer.train1Index == -1) {
        cout << "0" << endl;
        return 0;
    }

    // Output train 1
    char params1[10][100];
    strcpy(params1[0], "-i");
    strcpy(params1[1], trains[bestTransfer.train1Index].trainID);
    strcpy(params1[2], "-d");
    strcpy(params1[3], date);
    query_ticket(params1, 3);  // This will output the ticket info

    // Output train 2
    char params2[10][100];
    strcpy(params2[0], "-i");
    strcpy(params2[1], trains[bestTransfer.train2Index].trainID);
    strcpy(params2[2], "-d");
    strcpy(params2[3], date);
    query_ticket(params2, 3);

    return 0;
}

int query_train(char params[][100], int paramCount) {
    if (paramCount != 3) return -1;

    if (strcmp(params[0], "-i") != 0 || strcmp(params[2], "-d") != 0) return -1;

    char trainID[21], date[6];
    strcpy(trainID, params[1]);
    strcpy(date, params[3]);

    int trainIndex = findTrain(trainID);
    if (trainIndex == -1) return -1;

    Train& train = trains[trainIndex];

    // Check if date is in sale range
    int queryDate = dateToDays(date);
    int saleStart = dateToDays(train.saleDateStart);
    int saleEnd = dateToDays(train.saleDateEnd);

    if (queryDate < saleStart || queryDate > saleEnd) return -1;

    // Calculate day offset
    int dayOffset = queryDate - saleStart;

    // Output train info
    cout << train.trainID << " " << train.type << endl;

    // Output station info
    for (int i = 0; i < train.stationNum; i++) {
        cout << train.stations[i].name << " ";

        if (i == 0) {
            cout << "xx-xx xx:xx -> ";
            // Calculate departure time
            char departureTime[13];
            strcpy(departureTime, date);
            strcat(departureTime, " ");
            strcat(departureTime, train.startTime);
            cout << departureTime << " ";
        } else if (i == train.stationNum - 1) {
            // Calculate arrival time based on day offset
            char arrivalTime[13];
            strcpy(arrivalTime, date);
            strcat(arrivalTime, " ");
            strcat(arrivalTime, train.stations[i].arriveTime + 9);  // Extract time part
            cout << arrivalTime << " -> xx-xx xx:xx ";
        } else {
            // Calculate arrival and departure times
            char arrivalTime[13], departureTime[13];

            // Calculate arrival day
            int arriveDayOffset = dayOffset;
            if (train.stations[i].arriveTime[9] > train.startTime[0] ||
                (train.stations[i].arriveTime[9] == train.startTime[0] &&
                 train.stations[i].arriveTime[10] > train.startTime[1])) {
                arriveDayOffset++;
            }

            strcpy(arrivalTime, date);
            strcat(arrivalTime, " ");
            strcat(arrivalTime, train.stations[i].arriveTime + 9);

            // Calculate departure day
            int departDayOffset = dayOffset;
            if (train.stations[i].leaveTime[9] > train.startTime[0] ||
                (train.stations[i].leaveTime[9] == train.startTime[0] &&
                 train.stations[i].leaveTime[10] > train.startTime[1])) {
                departDayOffset++;
            }

            strcpy(departureTime, date);
            strcat(departureTime, " ");
            strcat(departureTime, train.stations[i].leaveTime + 9);

            cout << arrivalTime << " -> " << departureTime << " ";
        }

        cout << train.stations[i].price << " ";

        if (i == train.stationNum - 1) {
            cout << "x";
        } else {
            cout << train.stations[i].seat;
        }

        cout << endl;
    }

    return 0;
}

int delete_train(char params[][100], int paramCount) {
    if (paramCount != 1) return -1;

    if (strcmp(params[0], "-i") != 0) return -1;

    int trainIndex = findTrain(params[1]);
    if (trainIndex == -1) return -1;

    if (trains[trainIndex].released) return -1;

    // Remove train by shifting remaining trains
    for (int i = trainIndex; i < trainCount - 1; i++) {
        trains[i] = trains[i + 1];
    }
    trainCount--;
    saveData();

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
        } else if (command == "modify_profile") {
            result = modify_profile(params, paramCount);
        } else if (command == "add_train") {
            result = add_train(params, paramCount);
        } else if (command == "release_train") {
            result = release_train(params, paramCount);
        } else if (command == "query_train") {
            result = query_train(params, paramCount);
        } else if (command == "delete_train") {
            result = delete_train(params, paramCount);
        } else if (command == "query_ticket") {
            result = query_ticket(params, paramCount);
        } else if (command == "query_transfer") {
            result = query_transfer(params, paramCount);
        } else if (command == "buy_ticket") {
            result = buy_ticket(params, paramCount);
        } else if (command == "query_order") {
            result = query_order(params, paramCount);
        } else if (command == "refund_ticket") {
            result = refund_ticket(params, paramCount);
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