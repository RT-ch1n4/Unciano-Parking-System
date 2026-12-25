#include <iostream>
#include <string>
#include <iomanip>
#include <sstream>
#include <ctime>
#include <cstdlib>
#include <cctype>
using namespace std;


//  SYSTEM SETTINGS
const int LEVELS            = 3;
const int SLOTS_PER_LEVEL   = 15;
const int TOTAL_SLOTS       = LEVELS * SLOTS_PER_LEVEL;

const int MAX_HISTORY       = 500;       // history records kept in memory
const int HISTORY_WARNING   = 450;       // warn when history is almost full
const int MAX_WAITING       = 20;        // waiting list size
const int MAX_RESERVATIONS  = 9;         // 20% of 45 slots
const int OVERSTAY_MINUTES  = 12 * 60;   // parked longer than 12 hours = overstay
const int FULL_WARNING_PERCENT = 90;     // warn when lot is 90% full

// Names: the longest name allowed, and a table column wide enough to show all of it
const int MAX_NAME_LENGTH = 25;
const int NAME_WIDTH      = MAX_NAME_LENGTH + 2;

const int MAX_LOGIN_ATTEMPTS = 3;
const string ADMIN_USERNAME = "admin";
const string ADMIN_PIN      = "1234";

// Reservation hold choices (minutes)
const int NUM_HOLD_OPTIONS = 3;
const int HOLD_OPTIONS[NUM_HOLD_OPTIONS] = {15, 30, 60};

// Fees (in PHP)
const int BASE_HOURS           = 2;      // base fee covers the first 2 hours
const int LOST_TICKET_FEE      = 100;
const int PWD_DISCOUNT_PERCENT = 20;

//  CONSTANTS FOR SLOT STATUS, ZONES, VEHICLE TYPES, CATEGORIES
const int AVAILABLE = 0;
const int OCCUPIED  = 1;
const int RESERVED  = 2;

const int NUM_ZONES = 5;
const int ZONE_GENERAL    = 0;
const int ZONE_PWD        = 1;
const int ZONE_EMERGENCY  = 2;
const int ZONE_STAFF      = 3;
const int ZONE_MOTORCYCLE = 4;
const string ZONE_NAMES[NUM_ZONES] = {
    "General", "PWD/Senior", "Ambulance/Emergency", "Staff/Doctor", "Motorcycle"
};
const char ZONE_LETTERS[NUM_ZONES] = {'G', 'P', 'E', 'S', 'M'};

const int NUM_TYPES = 4;
const int TYPE_MOTORCYCLE = 1;
const string TYPE_NAMES[NUM_TYPES] = {"Car", "Motorcycle", "SUV", "Van"};
const int BASE_FEE[NUM_TYPES]       = {40, 20, 50, 60};   // first 2 hours
const int EXTRA_HOUR_FEE[NUM_TYPES] = {20, 10, 25, 30};   // each extra hour

const int NUM_CATEGORIES = 6;
const int CAT_PATIENT   = 0;
const int CAT_VISITOR   = 1;
const int CAT_STAFF     = 2;
const int CAT_DOCTOR    = 3;
const int CAT_PWD       = 4;
const int CAT_EMERGENCY = 5;
const string CATEGORY_NAMES[NUM_CATEGORIES] = {
    "Patient", "Visitor", "Staff", "Doctor", "PWD/Senior", "Ambulance/Emergency"
};

//  STRUCTS
struct Vehicle {
    int ticketNo;
    string plateNumber;
    int vehicleType;
    int category;
    string driverName;
    string timeIn;
    time_t timeInRaw;
};

struct ReserveInfo {
    string plateNumber;
    string reservedBy;
    int vehicleType;
    int category;
    string reserveTime;
    string expiresAt;
    time_t expiresAtRaw;
};

struct Slot {
    int status;
    int zone;
    Vehicle vehicle;
    ReserveInfo reservation;
};

struct HistoryRecord {
    string action;
    string plateNumber;
    string location;
    string timestamp;
    string person;
};

struct WaitEntry {
    string plateNumber;
    string driverName;
    int vehicleType;
    int category;
    string timeAdded;
};

struct Location {
    int level;
    int slot;
};

// GLOBAL DATA
Slot lot[LEVELS][SLOTS_PER_LEVEL];
HistoryRecord history[MAX_HISTORY];
int historyCount   = 0;
int historyDropped = 0;     
WaitEntry waiting[MAX_WAITING];
int waitingCount   = 0;
int nextTicketNo   = 1;
bool adminLoggedIn  = false;

// Session statistics (used for Reports screen)
int totalParked          = 0;
int totalExited          = 0;
int totalRevenue         = 0;
int totalMinutesParked   = 0;
int peakParked           = 0;
int lostTicketsCount     = 0;
int reservationsMade     = 0;
int reservationsUsed     = 0;
int reservationsCancelled = 0;
int reservationsExpired  = 0;
int parksPerLevel[LEVELS];
int servedByType[NUM_TYPES];
int revenueByType[NUM_TYPES];

// FUNCTION PROTOTYPES
// General helpers
string intToString(int n);
string trimText(string s);
string toUpperText(string s);
bool containsText(string text, string key);
string pad(string s, int width);
string twoDigits(int n);
string percentText(double value);
string readLine();
int getInt(string prompt, int minValue, int maxValue);
bool confirmAction(string prompt);
void pauseScreen();
void clearScreen();

// Input readers
string normalizePlate(string raw);
bool isValidPlate(string plate);
string readPlate(string prompt);
string readName(string prompt);
string readKey(string prompt, bool isPlate);
int readTicket(string prompt);
int chooseVehicleType();
int chooseCategory();

// Time helpers
time_t getNow();
string formatTime(time_t t);
string getCurrentTime();
int minutesBetween(time_t start, time_t end);
string formatDuration(int minutes);

// Labels
string ticketText(int ticketNo);
string slotLabel(int lvl, int slot);
string locationText(int lvl, int slot);

// Setup and data helpers
void initializeSystem();
void clearVehicle(int lvl, int slot);
void clearReservation(int lvl, int slot);
int countByStatus(int status);
int countZoneStatus(int zone, int status);
int countOverstay();
bool isOverstay(int lvl, int slot);
void addHistory(string action, string plate, string location, string person);

// Search helpers
bool findVehicleByPlate(string plate, int &outLevel, int &outSlot);
bool findVehicleByTicket(int ticketNo, int &outLevel, int &outSlot);
bool findReservationByPlate(string plate, int &outLevel, int &outSlot);

// Zone rules and slot picking
bool canUse(int zone, int vehicleType, int category);
int preferredZone(int vehicleType, int category);
void autoPickSlot(int vehicleType, int category, int &outLevel, int &outSlot);
bool manualPickSlot(int vehicleType, int category, int &outLevel, int &outSlot);
bool selectSlot(int vehicleType, int category, int &outLevel, int &outSlot);

// Fees
int billedHours(int minutes);
int computeBaseCharge(int vehicleType, int hours);
int computeDiscount(int category, int charge);

// Waiting list
int findWaitingIndex(string plate);
bool addToWaiting(string plate, string name, int vehicleType, int category);
void removeWaitingAt(int index);
void removeFromWaiting(string plate);
void notifyWaitingList(int lvl, int slot);
void offerWaitingList(string plate, int vehicleType, int category);
void viewWaitingList();

// Reservations
void checkExpiredReservations();

// Admin
bool adminLogin();
bool requireAdmin();
bool approveFreeExit();

// Screens / menu options
void displayDashboard();
void displayMainMenu();
void parkVehicle();
void removeVehicle();
void reserveSlot();
void cancelReservation();
void searchVehicle();
void printLayoutGrid();
void printLevel(int level);
void printParkingLayout();
void listParkedVehicles();
void editOrMoveVehicle();
void displaySlotSummary();
void displayRates();
void displayHistory();
void displayReports();
bool confirmExit();

// Printing helpers
void printVehicleDetails(int lvl, int slot);
void printReservationDetails(int lvl, int slot);
void printParkedHeader();
void printParkedRow(int lvl, int slot);

// Sorting
bool isBefore(Location a, Location b, int sortKey);
void sortLocations(Location list[], int n, int sortKey);
int collectParked(Location list[]);

//  MAIN
int main() {
    initializeSystem();
    bool running = true;

    while (running) {
        clearScreen();
        checkExpiredReservations();
        displayDashboard();
        displayMainMenu();

        int choice = getInt("\nEnter your choice: ", 0, 14);
        bool needPause = true;

        switch (choice) {
            case 1:  parkVehicle();        break;
            case 2:  removeVehicle();      break;
            case 3:  reserveSlot();        break;
            case 4:  cancelReservation();  break;
            case 5:  searchVehicle();      break;
            case 6:  printParkingLayout(); break;
            case 7:  listParkedVehicles(); break;
            case 8:  editOrMoveVehicle();  break;
            case 9:  displaySlotSummary(); break;
            case 10: viewWaitingList();    break;
            case 11: displayRates();       break;
            case 12: displayHistory();     break;
            case 13: displayReports();     break;
            case 14:
                if (adminLoggedIn) {
                    adminLoggedIn = false;
                    cout << "\nAdmin logged out.\n";
                } else {
                    adminLogin();
                }
                break;
            case 0:
                needPause = false;
                if (confirmExit()) {
                    cout << "\nAll rights reserved - Unciano Hospital Parking System.\n";
                    cout << "Exiting program...\n";
                    running = false;
                }
                break;
        }

        if (needPause) {
            pauseScreen();
        }
    }

    return 0;
}

//  GENERAL HELPERS
string intToString(int n) {
    ostringstream out;
    out << n;
    return out.str();
}

string trimText(string s) {
    int start = 0;
    int end = (int)s.length() - 1;
    while (start <= end && isspace((unsigned char)s[start])) {
        start++;
    }
    while (end >= start && isspace((unsigned char)s[end])) {
        end--;
    }
    return s.substr(start, end - start + 1);
}

string toUpperText(string s) {
    for (int i = 0; i < (int)s.length(); i++) {
        s[i] = (char)toupper((unsigned char)s[i]);
    }
    return s;
}

// Returns true if key is found inside text (not case-sensitive)
bool containsText(string text, string key) {
    return toUpperText(text).find(toUpperText(key)) != string::npos;
}

// Makes a string exactly width characters (adds spaces, or cuts if too long)
string pad(string s, int width) {
    if ((int)s.length() >= width) {
        s = s.substr(0, width - 1);
    }
    while ((int)s.length() < width) {
        s += " ";
    }
    return s;
}

string twoDigits(int n) {
    string text = intToString(n);
    if (n < 10) {
        text = "0" + text;
    }
    return text;
}

string percentText(double value) {
    ostringstream out;
    out << fixed << setprecision(1) << value << "%";
    return out.str();
}

// Reads one whole line. If the input is closed (Ctrl+Z / Ctrl+D), exit safely.
string readLine() {
    string line;
    if (!getline(cin, line)) {
        cout << "\n\nInput closed. Exiting program...\n";
        exit(0);
    }
    return line;
}

// Asks for a whole number between minValue and maxValue.
// Keeps asking until the user types a valid number (letters will not crash it).
int getInt(string prompt, int minValue, int maxValue) {
    while (true) {
        cout << prompt;
        string line = trimText(readLine());

        bool valid = (line.length() > 0 && line.length() <= 6);
        for (int i = 0; i < (int)line.length(); i++) {
            if (!isdigit((unsigned char)line[i])) {
                valid = false;
            }
        }

        if (valid) {
            int value = atoi(line.c_str());
            if (value >= minValue && value <= maxValue) {
                return value;
            }
        }
        cout << " Invalid input! Enter a number from " << minValue
             << " to " << maxValue << "!\n";
    }
}

bool confirmAction(string prompt) {
    while (true) {
        cout << prompt << " (Y/N): ";
        string line = toUpperText(trimText(readLine()));
        if (line == "Y") return true;
        if (line == "N") return false;
        cout << "  Please type Y or N only. \n";
    }
}

void pauseScreen() {
    cout << "\nPress Enter to continue...";
    readLine();
}

// Prints blank lines instead of using system("cls") so it works on any computer.
void clearScreen() {
    for (int i = 0; i < 40; i++) {
        cout << "\n";
    }
}

// INPUT READERS
// Removes spaces and dashes, then makes the plate UPPERCASE.
string normalizePlate(string raw) {
    string out = "";
    for (int i = 0; i < (int)raw.length(); i++) {
        if (raw[i] == ' ' || raw[i] == '-') {
            continue;
        }
        out += (char)toupper((unsigned char)raw[i]);
    }
    return out;
}

// Valid plate: 5-8 letters/numbers, with at least one letter and one number.
bool isValidPlate(string plate) {
    int len = (int)plate.length();
    if (len < 5 || len > 8) {
        return false;
    }
    bool hasLetter = false;
    bool hasDigit = false;
    for (int i = 0; i < len; i++) {
        unsigned char c = (unsigned char)plate[i];
        if (isalpha(c)) {
            hasLetter = true;
        } else if (isdigit(c)) {
            hasDigit = true;
        } else {
            return false;
        }
    }
    return hasLetter && hasDigit;
}

// Returns a valid, normalized plate. Returns "" if the user types 0 to cancel.
string readPlate(string prompt) {
    while (true) {
        cout << prompt;
        string raw = trimText(readLine());
        if (raw == "0") {
            return "";
        }
        string plate = normalizePlate(raw);
        if (isValidPlate(plate)) {
            return plate;
        }
        cout << "  Invalid plate! Use 5-8 letters/numbers with at least one\n"
             << "      letter and one number (example: ABC 1234). Type 0 to cancel.\n";
    }
}

string readName(string prompt) {
    while (true) {
        cout << prompt;
        string name = trimText(readLine());
        bool hasLetter = false;
        for (int i = 0; i < (int)name.length(); i++) {
            if (isalpha((unsigned char)name[i])) {
                hasLetter = true;
            }
        }
        if (name.length() >= 2 && (int)name.length() <= MAX_NAME_LENGTH && hasLetter) {
            return name;
        }
        cout << "  Invalid name! Use 2-" << MAX_NAME_LENGTH
             << " characters with at least one letter. \n";
    }
}

// Reads a search keyword. Returns "" if the user types 0 to cancel.
string readKey(string prompt, bool isPlate) {
    while (true) {
        cout << prompt;
        string raw = trimText(readLine());
        if (raw == "0") {
            return "";
        }
        string key;
        if (isPlate) {
            key = normalizePlate(raw);
        } else {
            key = toUpperText(raw);
        }
        if (key.length() >= 1) {
            return key;
        }
        cout << "  Please type something to search. Type 0 to cancel. \n";
    }
}

// Reads a ticket number such as T-0001 or 1. Returns 0 if cancelled.
int readTicket(string prompt) {
    while (true) {
        cout << prompt;
        string raw = toUpperText(trimText(readLine()));
        if (raw == "0") {
            return 0;
        }
        if (raw.length() >= 2 && raw[0] == 'T' && raw[1] == '-') {
            raw = raw.substr(2);
        }
        bool valid = (raw.length() >= 1 && raw.length() <= 6);
        for (int i = 0; i < (int)raw.length(); i++) {
            if (!isdigit((unsigned char)raw[i])) {
                valid = false;
            }
        }
        if (valid) {
            int number = atoi(raw.c_str());
            if (number >= 1) {
                return number;
            }
        }
        cout << "  Invalid ticket number! Example: T-0001. Type 0 to cancel. \n";
    }
}

int chooseVehicleType() {
    cout << "\nVehicle Type:\n";
    for (int i = 0; i < NUM_TYPES; i++) {
        cout << "  [" << (i + 1) << "] " << TYPE_NAMES[i] << "\n";
    }
    return getInt("Enter choice: ", 1, NUM_TYPES) - 1;
}

int chooseCategory() {
    cout << "\nDriver Category:\n";
    for (int i = 0; i < NUM_CATEGORIES; i++) {
        cout << "  [" << (i + 1) << "] " << CATEGORY_NAMES[i] << "\n";
    }
    return getInt("Enter choice: ", 1, NUM_CATEGORIES) - 1;
}

//  TIME HELPERS
time_t getNow() {
    return time(0);
}

string formatTime(time_t t) {
    tm* ltm = localtime(&t);
    char buffer[80];
    strftime(buffer, sizeof(buffer), "%m/%d/%Y %I:%M %p", ltm);
    return string(buffer);
}

string getCurrentTime() {
    return formatTime(getNow());
}

int minutesBetween(time_t start, time_t end) {
    double diff = difftime(end, start);
    if (diff < 0) {
        diff = 0;
    }
    return (int)(diff / 60);
}

string formatDuration(int minutes) {
    int h = minutes / 60;
    int m = minutes % 60;
    return intToString(h) + "h " + twoDigits(m) + "m";
}

//  LABELS
string ticketText(int ticketNo) {
    string number = intToString(ticketNo);
    while (number.length() < 4) {
        number = "0" + number;
    }
    return "T-" + number;
}

// Short label, L1-03 (Level 1, Slot 3). lvl and slot start at 0.
string slotLabel(int lvl, int slot) {
    return "L" + intToString(lvl + 1) + "-" + twoDigits(slot + 1);
}

string locationText(int lvl, int slot) {
    return "Level " + intToString(lvl + 1) + " - Slot " + intToString(slot + 1)
         + " [" + ZONE_NAMES[lot[lvl][slot].zone] + " zone]";
}

//  SETUP AND DATA HELPERS
void clearVehicle(int lvl, int slot) {
    lot[lvl][slot].vehicle.ticketNo    = 0;
    lot[lvl][slot].vehicle.plateNumber = "";
    lot[lvl][slot].vehicle.vehicleType = 0;
    lot[lvl][slot].vehicle.category    = 0;
    lot[lvl][slot].vehicle.driverName  = "";
    lot[lvl][slot].vehicle.timeIn      = "";
    lot[lvl][slot].vehicle.timeInRaw   = 0;
}

void clearReservation(int lvl, int slot) {
    lot[lvl][slot].reservation.plateNumber  = "";
    lot[lvl][slot].reservation.reservedBy   = "";
    lot[lvl][slot].reservation.vehicleType  = 0;
    lot[lvl][slot].reservation.category     = 0;
    lot[lvl][slot].reservation.reserveTime  = "";
    lot[lvl][slot].reservation.expiresAt    = "";
    lot[lvl][slot].reservation.expiresAtRaw = 0;
}

void initializeSystem() {
    for (int lvl = 0; lvl < LEVELS; lvl++) {
        for (int s = 0; s < SLOTS_PER_LEVEL; s++) {
            lot[lvl][s].status = AVAILABLE;
            lot[lvl][s].zone = ZONE_GENERAL;

            if (lvl == 0) {
                if (s < 3) {
                    lot[lvl][s].zone = ZONE_PWD;
                } else if (s < 5) {
                    lot[lvl][s].zone = ZONE_EMERGENCY;
                } else if (s >= 10) {
                    lot[lvl][s].zone = ZONE_MOTORCYCLE;
                }
            } else if (lvl == 1) {
                if (s < 5) {
                    lot[lvl][s].zone = ZONE_STAFF;
                }
            }

            clearVehicle(lvl, s);
            clearReservation(lvl, s);
        }
        parksPerLevel[lvl] = 0;
    }
    for (int t = 0; t < NUM_TYPES; t++) {
        servedByType[t] = 0;
        revenueByType[t] = 0;
    }
    historyCount = 0;
    historyDropped = 0;
    waitingCount = 0;
    nextTicketNo = 1;
}

int countByStatus(int status) {
    int count = 0;
    for (int lvl = 0; lvl < LEVELS; lvl++) {
        for (int s = 0; s < SLOTS_PER_LEVEL; s++) {
            if (lot[lvl][s].status == status) {
                count++;
            }
        }
    }
    return count;
}

int countZoneStatus(int zone, int status) {
    int count = 0;
    for (int lvl = 0; lvl < LEVELS; lvl++) {
        for (int s = 0; s < SLOTS_PER_LEVEL; s++) {
            if (lot[lvl][s].zone == zone && lot[lvl][s].status == status) {
                count++;
            }
        }
    }
    return count;
}

bool isOverstay(int lvl, int slot) {
    if (lot[lvl][slot].status != OCCUPIED) {
        return false;
    }
    return minutesBetween(lot[lvl][slot].vehicle.timeInRaw, getNow()) > OVERSTAY_MINUTES;
}

int countOverstay() {
    int count = 0;
    for (int lvl = 0; lvl < LEVELS; lvl++) {
        for (int s = 0; s < SLOTS_PER_LEVEL; s++) {
            if (isOverstay(lvl, s)) {
                count++;
            }
        }
    }
    return count;
}

// Adds a record to the history log.
// When the log is full, the oldest record is removed (and counted) - never silent.
void addHistory(string action, string plate, string location, string person) {
    if (historyCount == MAX_HISTORY) {
        for (int i = 1; i < MAX_HISTORY; i++) {
            history[i - 1] = history[i];
        }
        historyCount--;
        historyDropped++;
    }
    history[historyCount].action      = action;
    history[historyCount].plateNumber = plate;
    history[historyCount].location    = location;
    history[historyCount].timestamp   = getCurrentTime();
    history[historyCount].person      = person;
    historyCount++;
}

//  SEARCH HELPERS
bool findVehicleByPlate(string plate, int &outLevel, int &outSlot) {
    for (int lvl = 0; lvl < LEVELS; lvl++) {
        for (int s = 0; s < SLOTS_PER_LEVEL; s++) {
            if (lot[lvl][s].status == OCCUPIED &&
                lot[lvl][s].vehicle.plateNumber == plate) {
                outLevel = lvl;
                outSlot = s;
                return true;
            }
        }
    }
    return false;
}

bool findVehicleByTicket(int ticketNo, int &outLevel, int &outSlot) {
    for (int lvl = 0; lvl < LEVELS; lvl++) {
        for (int s = 0; s < SLOTS_PER_LEVEL; s++) {
            if (lot[lvl][s].status == OCCUPIED &&
                lot[lvl][s].vehicle.ticketNo == ticketNo) {
                outLevel = lvl;
                outSlot = s;
                return true;
            }
        }
    }
    return false;
}

bool findReservationByPlate(string plate, int &outLevel, int &outSlot) {
    for (int lvl = 0; lvl < LEVELS; lvl++) {
        for (int s = 0; s < SLOTS_PER_LEVEL; s++) {
            if (lot[lvl][s].status == RESERVED &&
                lot[lvl][s].reservation.plateNumber == plate) {
                outLevel = lvl;
                outSlot = s;
                return true;
            }
        }
    }
    return false;
}

// ZONE RULES AND SLOT PICKING
// Can this vehicle/driver use a slot in this zone?
bool canUse(int zone, int vehicleType, int category) {
    if (vehicleType == TYPE_MOTORCYCLE) {
        return zone == ZONE_MOTORCYCLE;       // motorcycles: motorcycle zone only
    }
    if (zone == ZONE_MOTORCYCLE) {
        return false;                         // other vehicles: never in motorcycle zone
    }
    if (zone == ZONE_GENERAL) {
        return true;                          // everyone can use general slots
    }
    if (zone == ZONE_PWD) {
        return category == CAT_PWD;
    }
    if (zone == ZONE_EMERGENCY) {
        return category == CAT_EMERGENCY;
    }
    if (zone == ZONE_STAFF) {
        return category == CAT_STAFF || category == CAT_DOCTOR;
    }
    return false;
}

// The zone that the automated picker tries FIRST.
int preferredZone(int vehicleType, int category) {
    if (vehicleType == TYPE_MOTORCYCLE) return ZONE_MOTORCYCLE;
    if (category == CAT_PWD)            return ZONE_PWD;
    if (category == CAT_EMERGENCY)      return ZONE_EMERGENCY;
    if (category == CAT_STAFF || category == CAT_DOCTOR) return ZONE_STAFF;
    return ZONE_GENERAL;
}

// Automated picker: first looks in the preferred zone, then any allowed zone.
// Sets outLevel = -1 if there is no available slot for this vehicle.
void autoPickSlot(int vehicleType, int category, int &outLevel, int &outSlot) {
    outLevel = -1;
    outSlot = -1;
    int wanted = preferredZone(vehicleType, category);

    for (int lvl = 0; lvl < LEVELS; lvl++) {
        for (int s = 0; s < SLOTS_PER_LEVEL; s++) {
            if (lot[lvl][s].status == AVAILABLE && lot[lvl][s].zone == wanted) {
                outLevel = lvl;
                outSlot = s;
                return;
            }
        }
    }
    for (int lvl = 0; lvl < LEVELS; lvl++) {
        for (int s = 0; s < SLOTS_PER_LEVEL; s++) {
            if (lot[lvl][s].status == AVAILABLE &&
                canUse(lot[lvl][s].zone, vehicleType, category)) {
                outLevel = lvl;
                outSlot = s;
                return;
            }
        }
    }
}

// Manual picker: keeps asking until a valid slot is chosen. Returns false if cancelled.
bool manualPickSlot(int vehicleType, int category, int &outLevel, int &outSlot) {
    outLevel = -1;
    outSlot = -1;
    printLayoutGrid();

    while (true) {
        int lvl = getInt("\nEnter Level (1-" + intToString(LEVELS) + ", 0 to cancel): ",
                         0, LEVELS);
        if (lvl == 0) {
            return false;
        }
        int slot = getInt("Enter Slot Number (1-" + intToString(SLOTS_PER_LEVEL)
                          + ", 0 to cancel): ", 0, SLOTS_PER_LEVEL);
        if (slot == 0) {
            return false;
        }

        int l = lvl - 1;
        int s = slot - 1;

        if (lot[l][s].status == OCCUPIED) {
            cout << "   Slot " << slot << " on Level " << lvl
                 << " is OCCUPIED. Choose another slot. \n";
        } else if (lot[l][s].status == RESERVED) {
            cout << "   Slot " << slot << " on Level " << lvl
                 << " is RESERVED. Choose another slot. \n";
        } else if (!canUse(lot[l][s].zone, vehicleType, category)) {
            cout << "   Slot " << slot << " on Level " << lvl << " is in the "
                 << ZONE_NAMES[lot[l][s].zone]
                 << " zone, which this vehicle cannot use. \n";
        } else {
            outLevel = l;
            outSlot = s;
            return true;
        }
    }
}

// Asks Automated or Manual, then picks the slot. Returns false if no slot was chosen.
bool selectSlot(int vehicleType, int category, int &outLevel, int &outSlot) {
    cout << "\nSlot Selection:\n";
    cout << "  [1] Automated Slot Selection\n";
    cout << "  [2] Manual Slot Selection\n";
    int choice = getInt("Enter choice: ", 1, 2);

    if (choice == 1) {
        autoPickSlot(vehicleType, category, outLevel, outSlot);
        if (outLevel == -1) {
            cout << "\n No available slot for this vehicle. \n";
            return false;
        }
        cout << "\n>> Automated Picker assigned: " << locationText(outLevel, outSlot) << "\n";
        return true;
    }
    return manualPickSlot(vehicleType, category, outLevel, outSlot);
}

// FEES
// Any part of an hour counts as a full hour. Minimum is 1 hour.
int billedHours(int minutes) {
    int hours = (minutes + 59) / 60;
    if (hours < 1) {
        hours = 1;
    }
    return hours;
}

int computeBaseCharge(int vehicleType, int hours) {
    int fee = BASE_FEE[vehicleType];
    if (hours > BASE_HOURS) {
        fee += (hours - BASE_HOURS) * EXTRA_HOUR_FEE[vehicleType];
    }
    return fee;
}

// PWD/Senior = 20% discount, Ambulance/Emergency = free.
int computeDiscount(int category, int charge) {
    if (category == CAT_EMERGENCY) {
        return charge;
    }
    if (category == CAT_PWD) {
        return charge * PWD_DISCOUNT_PERCENT / 100;
    }
    return 0;
}

//  WAITING LIST (first come, first served)
int findWaitingIndex(string plate) {
    for (int i = 0; i < waitingCount; i++) {
        if (waiting[i].plateNumber == plate) {
            return i;
        }
    }
    return -1;
}

bool addToWaiting(string plate, string name, int vehicleType, int category) {
    if (waitingCount >= MAX_WAITING) {
        return false;
    }
    waiting[waitingCount].plateNumber = plate;
    waiting[waitingCount].driverName  = name;
    waiting[waitingCount].vehicleType = vehicleType;
    waiting[waitingCount].category    = category;
    waiting[waitingCount].timeAdded   = getCurrentTime();
    waitingCount++;
    return true;
}

void removeWaitingAt(int index) {
    for (int i = index + 1; i < waitingCount; i++) {
        waiting[i - 1] = waiting[i];
    }
    waitingCount--;
}

void removeFromWaiting(string plate) {
    int index = findWaitingIndex(plate);
    if (index != -1) {
        removeWaitingAt(index);
    }
}

// Called after a slot becomes free. Tells the guard who is next in line.
void notifyWaitingList(int lvl, int slot) {
    for (int i = 0; i < waitingCount; i++) {
        if (canUse(lot[lvl][slot].zone, waiting[i].vehicleType, waiting[i].category)) {
            cout << "\n  >> WAITING LIST ALERT: " << slotLabel(lvl, slot)
                 << " is now free. Next in line: #" << (i + 1) << " "
                 << waiting[i].plateNumber << " (" << waiting[i].driverName << ").\n";
            return;
        }
    }
}

void offerWaitingList(string plate, int vehicleType, int category) {
    int index = findWaitingIndex(plate);
    if (index != -1) {
        cout << "\nThis plate is already in the waiting list at position #"
             << (index + 1) << ".\n";
        return;
    }
    if (waitingCount >= MAX_WAITING) {
        cout << "\nThe waiting list is also full (" << MAX_WAITING << " vehicles).\n";
        return;
    }
    if (confirmAction("\nAdd this vehicle to the waiting list?")) {
        string name = readName("Enter Driver's Name: ");
        addToWaiting(plate, name, vehicleType, category);
        addHistory("WAIT-ADD", plate, "-", name);
        cout << "\nAdded to the waiting list at position #" << waitingCount << ".\n";
    }
}

void viewWaitingList() {
    cout << "\n==================================\n";
    cout << "           WAITING LIST\n";
    cout << "==================================\n";

    if (waitingCount == 0) {
        cout << "\n  The waiting list is empty.\n";
        return;
    }

    cout << "\n  " << pad("#", 4) << pad("Plate", 10) << pad("Type", 12)
         << pad("Category", 21) << pad("Driver", NAME_WIDTH) << "Slot Ready?\n";
    cout << "  " << string(85, '-') << "\n";
    for (int i = 0; i < waitingCount; i++) {
        int l, s;
        autoPickSlot(waiting[i].vehicleType, waiting[i].category, l, s);
        cout << "  " << pad(intToString(i + 1), 4)
             << pad(waiting[i].plateNumber, 10)
             << pad(TYPE_NAMES[waiting[i].vehicleType], 12)
             << pad(CATEGORY_NAMES[waiting[i].category], 21)
             << pad(waiting[i].driverName, NAME_WIDTH)
             << (l != -1 ? "YES" : "No") << "\n";
    }
    cout << "  " << string(85, '-') << "\n";
    cout << "  Total waiting: " << waitingCount << "\n";
    cout << "\n  To park a waiting vehicle, use option 1 when a slot is ready.\n";

    int pick = getInt("\nEnter # to remove from the list (0 to go back): ", 0, waitingCount);
    if (pick != 0) {
        string plate = waiting[pick - 1].plateNumber;
        string name = waiting[pick - 1].driverName;
        if (confirmAction("Remove " + plate + " from the waiting list?")) {
            removeWaitingAt(pick - 1);
            addHistory("WAIT-REMOVE", plate, "-", name);
            cout << "\nRemoved from the waiting list.\n";
        } else {
            cout << "\nNo changes made.\n";
        }
    }
}

//  RESERVATION EXPIRY (auto-release of no-shows)
void checkExpiredReservations() {
    time_t now = getNow();
    for (int lvl = 0; lvl < LEVELS; lvl++) {
        for (int s = 0; s < SLOTS_PER_LEVEL; s++) {
            if (lot[lvl][s].status == RESERVED &&
                difftime(now, lot[lvl][s].reservation.expiresAtRaw) >= 0) {

                string plate = lot[lvl][s].reservation.plateNumber;
                string person = lot[lvl][s].reservation.reservedBy;

                cout << "\n  [!] Reservation for " << plate << " at "
                     << slotLabel(lvl, s) << " EXPIRED (no-show). Slot released.\n";

                addHistory("RESERVE-EXPIRED", plate, slotLabel(lvl, s), person);
                clearReservation(lvl, s);
                lot[lvl][s].status = AVAILABLE;
                reservationsExpired++;
                notifyWaitingList(lvl, s);
            }
        }
    }
}

//  ADMIN LOGIN
bool adminLogin() {
    cout << "\n==================================\n";
    cout << "            ADMIN LOGIN\n";
    cout << "==================================\n";

    for (int attempt = 1; attempt <= MAX_LOGIN_ATTEMPTS; attempt++) {
        cout << "Username: ";
        string user = trimText(readLine());
        cout << "PIN     : ";
        string pin = trimText(readLine());

        if (user == ADMIN_USERNAME && pin == ADMIN_PIN) {
            adminLoggedIn = true;
            cout << "\nLogin successful. Welcome, Admin!\n";
            return true;
        }
        int left = MAX_LOGIN_ATTEMPTS - attempt;
        if (left > 0) {
            cout << "\n Wrong username or PIN. Attempts left: " << left << " \n";
        }
    }
    cout << "\n Too many failed attempts. \n";
    return false;
}

bool requireAdmin() {
    if (adminLoggedIn) {
        return true;
    }
    cout << "\nThis section is for ADMIN only. Please log in.\n";
    return adminLogin();
}

// Free (emergency) parking must be approved by an Admin, otherwise anyone could
// tag a car as "Ambulance/Emergency" and leave without paying.
// The approval covers this one exit only: a guard stays a guard afterwards.
bool approveFreeExit() {
    if (adminLoggedIn) {
        return true;
    }
    cout << "\n  Free Ambulance/Emergency parking needs ADMIN approval.\n";
    if (!confirmAction("Is an Admin here to approve it?")) {
        return false;
    }
    bool approved = adminLogin();
    adminLoggedIn = false;
    if (approved) {
        cout << "Approved for this exit only. Back to Guard access.\n";
    }
    return approved;
}

//  DASHBOARD AND MENU
void displayDashboard() {
    int vacant   = countByStatus(AVAILABLE);
    int parked   = countByStatus(OCCUPIED);
    int reserved = countByStatus(RESERVED);
    int used     = parked + reserved;

    cout << "\n==============================================\n";
    cout << "        UNCIANO HOSPITAL PARKING SYSTEM\n";
    cout << "               (3-Level Parking)\n";
    cout << "==============================================\n";
    cout << "  Vacant: " << vacant << "   Parked: " << parked
         << "   Reserved: " << reserved << "   Total: " << TOTAL_SLOTS << "\n";
    cout << "  Utilization: " << percentText(used * 100.0 / TOTAL_SLOTS)
         << "   Waiting list: " << waitingCount << "\n";
    cout << "  Access: " << (adminLoggedIn ? "ADMIN" : "Guard") << "\n";

    if (vacant == 0) {
        cout << "  [!] PARKING LOT IS FULL!\n";
    } else if (used * 100 >= FULL_WARNING_PERCENT * TOTAL_SLOTS) {
        cout << "  [!] WARNING: Parking lot is " << FULL_WARNING_PERCENT
             << "% full or more!\n";
    }

    int over = countOverstay();
    if (over > 0) {
        cout << "  [!] OVERSTAY ALERT: " << over << " vehicle(s) parked over "
             << (OVERSTAY_MINUTES / 60) << " hours.\n";
    }
    if (historyCount >= HISTORY_WARNING) {
        cout << "  [!] History log is almost full (" << historyCount << "/"
             << MAX_HISTORY << "). Oldest records will be replaced.\n";
    }
}

void displayMainMenu() {
    cout << "\n               MAIN MENU\n";
    cout << "-------------------------------------------\n";
    cout << "  [1]  Park a Vehicle\n";
    cout << "  [2]  Vehicle Exit & Payment\n";
    cout << "  [3]  Reserve a Slot\n";
    cout << "  [4]  Cancel Reservation\n";
    cout << "  [5]  Search Vehicle\n";
    cout << "  [6]  View Parking Layout\n";
    cout << "  [7]  List Parked Vehicles (sorted)\n";
    cout << "  [8]  Move / Edit Vehicle\n";
    cout << "  [9]  Slot Summary\n";
    cout << "  [10] Waiting List\n";
    cout << "  [11] Parking Rates & Zone Rules\n";
    cout << "  [12] History Log          (Admin)\n";
    cout << "  [13] Reports              (Admin)\n";
    cout << "  [14] Admin " << (adminLoggedIn ? "Logout" : "Login") << "\n";
    cout << "  [0]  Exit Program\n";
    cout << "-------------------------------------------";
}

bool confirmExit() {
    int parked = countByStatus(OCCUPIED);
    int reserved = countByStatus(RESERVED);
    if (parked > 0 || reserved > 0) {
        cout << "\n WARNING: " << parked << " vehicle(s) are still parked and "
             << reserved << " slot(s) are reserved. \n";
        cout << "All data will be LOST when the program closes.\n";
        return confirmAction("Exit anyway?");
    }
    return confirmAction("\nExit the program?");
}

//  PRINTING HELPERS
void printVehicleDetails(int lvl, int slot) {
    Vehicle v = lot[lvl][slot].vehicle;
    int mins = minutesBetween(v.timeInRaw, getNow());

    cout << "\n==================================\n";
    cout << "        VEHICLE FOUND (PARKED)\n";
    cout << "==================================\n";
    cout << "  Location     : " << locationText(lvl, slot) << "\n";
    cout << "  Ticket No.   : " << ticketText(v.ticketNo) << "\n";
    cout << "  Plate Number : " << v.plateNumber << "\n";
    cout << "  Vehicle Type : " << TYPE_NAMES[v.vehicleType] << "\n";
    cout << "  Category     : " << CATEGORY_NAMES[v.category] << "\n";
    cout << "  Driver       : " << v.driverName << "\n";
    cout << "  Time In      : " << v.timeIn << "\n";
    cout << "  Time Parked  : " << formatDuration(mins);
    if (isOverstay(lvl, slot)) {
        cout << "  (OVERSTAY!)";
    }
    cout << "\n  Status       : PARKED\n";
    cout << "==================================\n";
}

void printReservationDetails(int lvl, int slot) {
    ReserveInfo r = lot[lvl][slot].reservation;

    cout << "\n==================================\n";
    cout << "       VEHICLE FOUND (RESERVED)\n";
    cout << "==================================\n";
    cout << "  Location     : " << locationText(lvl, slot) << "\n";
    cout << "  Plate Number : " << r.plateNumber << "\n";
    cout << "  Vehicle Type : " << TYPE_NAMES[r.vehicleType] << "\n";
    cout << "  Category     : " << CATEGORY_NAMES[r.category] << "\n";
    cout << "  Reserved By  : " << r.reservedBy << "\n";
    cout << "  Reserved At  : " << r.reserveTime << "\n";
    cout << "  Expires At   : " << r.expiresAt << "\n";
    cout << "  Status       : RESERVED\n";
    cout << "==================================\n";
}

void printParkedHeader() {
    cout << "  " << pad("Slot", 7) << pad("Ticket", 8) << pad("Plate", 10)
         << pad("Type", 11) << pad("Driver", NAME_WIDTH) << pad("Time In", 20) << "Stay\n";
    cout << "  " << string(91, '-') << "\n";
}

void printParkedRow(int lvl, int slot) {
    Vehicle v = lot[lvl][slot].vehicle;
    int mins = minutesBetween(v.timeInRaw, getNow());
    cout << "  " << pad(slotLabel(lvl, slot), 7)
         << pad(ticketText(v.ticketNo), 8)
         << pad(v.plateNumber, 10)
         << pad(TYPE_NAMES[v.vehicleType], 11)
         << pad(v.driverName, NAME_WIDTH)
         << pad(v.timeIn, 20)
         << formatDuration(mins)
         << (isOverstay(lvl, slot) ? "*" : "") << "\n";
}

//  OPTION 1: PARK A VEHICLE
void parkVehicle() {
    cout << "\n==================================\n";
    cout << "           PARK A VEHICLE\n";
    cout << "==================================\n";

    string plate = readPlate("\nEnter Plate Number (0 to cancel): ");
    if (plate == "") {
        cout << "\nParking cancelled.\n";
        return;
    }

    int lvl = -1, slot = -1;
    int foundLvl, foundSlot;

    if (findVehicleByPlate(plate, foundLvl, foundSlot)) {
        cout << "\n Vehicle '" << plate << "' is ALREADY PARKED at "
             << locationText(foundLvl, foundSlot) << "! \n";
        return;
    }

    int vehicleType = 0;
    int category = 0;
    bool useReservation = false;

    if (findReservationByPlate(plate, foundLvl, foundSlot)) {
        cout << "\n Vehicle '" << plate << "' has a RESERVATION at "
             << locationText(foundLvl, foundSlot) << ". \n";
        cout << "  Reserved By : " << lot[foundLvl][foundSlot].reservation.reservedBy << "\n";
        cout << "  Expires At  : " << lot[foundLvl][foundSlot].reservation.expiresAt << "\n";

        if (!confirmAction("\nPark this vehicle in its reserved slot?")) {
            cout << "\nParking cancelled. (To park elsewhere, cancel the reservation first - option 4.)\n";
            return;
        }
        useReservation = true;
        lvl = foundLvl;
        slot = foundSlot;
        vehicleType = lot[lvl][slot].reservation.vehicleType;
        category = lot[lvl][slot].reservation.category;
    } else {
        vehicleType = chooseVehicleType();
        category = chooseCategory();

        int testLvl, testSlot;
        autoPickSlot(vehicleType, category, testLvl, testSlot);
        if (testLvl == -1) {
            cout << "\n No available slot for a " << TYPE_NAMES[vehicleType]
                 << " (" << CATEGORY_NAMES[category] << ") right now. \n";
            offerWaitingList(plate, vehicleType, category);
            return;
        }
    }

    string driver = readName("\nEnter Driver's Name: ");

    if (!useReservation) {
        if (!selectSlot(vehicleType, category, lvl, slot)) {
            cout << "\nParking cancelled.\n";
            return;
        }
    }

    cout << "\n--- Parking Summary ---\n";
    cout << "  Location     : " << locationText(lvl, slot) << "\n";
    cout << "  Plate Number : " << plate << "\n";
    cout << "  Vehicle Type : " << TYPE_NAMES[vehicleType] << "\n";
    cout << "  Category     : " << CATEGORY_NAMES[category] << "\n";
    cout << "  Driver       : " << driver << "\n";

    if (!confirmAction("\nDo you want to proceed with parking?")) {
        cout << "\nParking cancelled.\n";
        return;
    }

    // Only AFTER the final confirmation do we change any data.
    if (useReservation) {
        clearReservation(lvl, slot);
        reservationsUsed++;
    }

    lot[lvl][slot].vehicle.ticketNo    = nextTicketNo;
    nextTicketNo++;
    lot[lvl][slot].vehicle.plateNumber = plate;
    lot[lvl][slot].vehicle.vehicleType = vehicleType;
    lot[lvl][slot].vehicle.category    = category;
    lot[lvl][slot].vehicle.driverName  = driver;
    lot[lvl][slot].vehicle.timeIn      = getCurrentTime();
    lot[lvl][slot].vehicle.timeInRaw   = getNow();
    lot[lvl][slot].status = OCCUPIED;

    removeFromWaiting(plate);

    totalParked++;
    parksPerLevel[lvl]++;
    int parkedNow = countByStatus(OCCUPIED);
    if (parkedNow > peakParked) {
        peakParked = parkedNow;
    }

    addHistory("PARK-IN", plate, slotLabel(lvl, slot), driver);

    cout << "\n==================================\n";
    cout << "     VEHICLE SUCCESSFULLY PARKED!\n";
    cout << "==================================\n";
    cout << "  PARKING TICKET : " << ticketText(lot[lvl][slot].vehicle.ticketNo) << "\n";
    cout << "  Location       : " << locationText(lvl, slot) << "\n";
    cout << "  Plate Number   : " << plate << "\n";
    cout << "  Time In        : " << lot[lvl][slot].vehicle.timeIn << "\n";
    cout << "==================================\n";
    cout << "  Please keep your ticket. A lost ticket costs PHP "
         << LOST_TICKET_FEE << " extra.\n";
}

//  OPTION 2: VEHICLE EXIT AND PAYMENT
void removeVehicle() {
    cout << "\n==================================\n";
    cout << "      VEHICLE EXIT & PAYMENT\n";
    cout << "==================================\n";

    int lvl = -1, slot = -1;
    bool lostTicket = false;

    if (confirmAction("\nDoes the driver have the parking ticket?")) {
        int ticket = readTicket("Enter Ticket Number (example T-0001, 0 to cancel): ");
        if (ticket == 0) {
            cout << "\nExit cancelled.\n";
            return;
        }
        if (!findVehicleByTicket(ticket, lvl, slot)) {
            cout << "\n Ticket " << ticketText(ticket) << " is not valid or the vehicle already left. \n";
            return;
        }
    } else {
        lostTicket = true;
        string plate = readPlate("Enter Plate Number (0 to cancel): ");
        if (plate == "") {
            cout << "\nExit cancelled.\n";
            return;
        }
        if (!findVehicleByPlate(plate, lvl, slot)) {
            cout << "\n Vehicle '" << plate << "' is NOT currently parked. \n";
            return;
        }
        // Lost ticket: verify the driver before releasing the vehicle
        string answer = readName("Verification - enter the driver's name: ");
        if (toUpperText(answer) != toUpperText(lot[lvl][slot].vehicle.driverName)) {
            cout << "\n Verification FAILED. The name does not match our record. \n";
            return;
        }
        cout << "\nVerification successful.\n";
    }

    Vehicle v = lot[lvl][slot].vehicle;
    time_t now = getNow();
    int minutes = minutesBetween(v.timeInRaw, now);
    int hours = billedHours(minutes);
    int charge = computeBaseCharge(v.vehicleType, hours);
    bool freeExit = false;
    if (v.category == CAT_EMERGENCY) {
        freeExit = approveFreeExit();
        if (!freeExit) {
            cout << "\n  [!] Not approved: the regular rate applies.\n";
        }
    }
    int discount = 0;
    if (v.category != CAT_EMERGENCY || freeExit) {
        discount = computeDiscount(v.category, charge);
    }
    int lostFee = 0;
    if (lostTicket && !freeExit) {
        lostFee = LOST_TICKET_FEE;
    }
    int total = charge - discount + lostFee;

    cout << "\n--- Vehicle Found ---\n";
    cout << "  Ticket No.   : " << ticketText(v.ticketNo) << "\n";
    cout << "  Location     : " << locationText(lvl, slot) << "\n";
    cout << "  Plate Number : " << v.plateNumber << "\n";
    cout << "  Vehicle Type : " << TYPE_NAMES[v.vehicleType] << "\n";
    cout << "  Category     : " << CATEGORY_NAMES[v.category] << "\n";
    cout << "  Driver       : " << v.driverName << "\n";
    cout << "  Time In      : " << v.timeIn << "\n";
    cout << "  Time Out     : " << formatTime(now) << "\n";
    cout << "  Time Parked  : " << formatDuration(minutes)
         << "  (billed: " << hours << " hour" << (hours == 1 ? "" : "s") << ")\n";

    cout << "\n--- Bill ---\n";
    cout << "  Parking charge        : PHP " << charge << "\n";
    if (discount > 0) {
        if (v.category == CAT_EMERGENCY) {
            cout << "  Emergency (free)      : - PHP " << discount << "\n";
        } else {
            cout << "  PWD/Senior discount   : - PHP " << discount << "\n";
        }
    }
    if (lostFee > 0) {
        cout << "  Lost ticket fee       : + PHP " << lostFee << "\n";
    }
    cout << "  ---------------------------------\n";
    cout << "  TOTAL DUE             : PHP " << total << "\n";

    if (!confirmAction("\nProceed with vehicle exit?")) {
        cout << "\nExit cancelled.\n";
        return;
    }

    int paid = total;
    if (total > 0) {
        while (true) {
            paid = getInt("Enter amount paid in PHP (0 to cancel): ", 0, 100000);
            if (paid == 0) {
                cout << "\nExit cancelled. No payment recorded.\n";
                return;
            }
            if (paid >= total) {
                break;
            }
            cout << "   Amount is less than the total due (PHP " << total << "). \n";
        }
    } else {
        cout << "\nNo payment needed.\n";
    }

    // Record everything
    totalExited++;
    totalRevenue += total;
    totalMinutesParked += minutes;
    servedByType[v.vehicleType]++;
    revenueByType[v.vehicleType] += total;
    if (lostTicket) {
        lostTicketsCount++;
    }
    addHistory("PARK-OUT", v.plateNumber, slotLabel(lvl, slot), v.driverName);
    if (freeExit) {
        addHistory("FREE-EXIT", v.plateNumber, slotLabel(lvl, slot), v.driverName);
    }

    cout << "\n==================================\n";
    cout << "        VEHICLE EXIT RECEIPT\n";
    cout << "==================================\n";
    cout << "  Ticket No.   : " << ticketText(v.ticketNo) << "\n";
    cout << "  Plate Number : " << v.plateNumber << "\n";
    cout << "  Driver       : " << v.driverName << "\n";
    cout << "  Time In      : " << v.timeIn << "\n";
    cout << "  Time Out     : " << formatTime(now) << "\n";
    cout << "  Time Parked  : " << formatDuration(minutes) << "\n";
    cout << "  Total Paid   : PHP " << total << "\n";
    if (total > 0) {
        cout << "  Amount Given : PHP " << paid << "\n";
        cout << "  Change       : PHP " << (paid - total) << "\n";
    }
    cout << "  " << slotLabel(lvl, slot) << " is now AVAILABLE.\n";
    cout << "==================================\n";

    clearVehicle(lvl, slot);
    lot[lvl][slot].status = AVAILABLE;
    notifyWaitingList(lvl, slot);
}

//  OPTION 3: RESERVE A SLOT
void reserveSlot() {
    cout << "\n==================================\n";
    cout << "          RESERVE A SLOT\n";
    cout << "==================================\n";

    int reservedNow = countByStatus(RESERVED);
    if (reservedNow >= MAX_RESERVATIONS) {
        cout << "\n Reservation limit reached (" << MAX_RESERVATIONS
             << " at a time) so walk-in drivers still have slots. \n";
        return;
    }

    string plate = readPlate("\nEnter Plate Number to reserve (0 to cancel): ");
    if (plate == "") {
        cout << "\nReservation cancelled.\n";
        return;
    }

    int foundLvl, foundSlot;
    if (findVehicleByPlate(plate, foundLvl, foundSlot)) {
        cout << "\n Vehicle '" << plate << "' is already parked! \n";
        return;
    }
    if (findReservationByPlate(plate, foundLvl, foundSlot)) {
        cout << "\n Vehicle '" << plate << "' already has a reservation at "
             << locationText(foundLvl, foundSlot) << "! \n";
        return;
    }

    string reservedBy = readName("Enter Name of Person Reserving: ");
    int vehicleType = chooseVehicleType();
    int category = chooseCategory();

    int testLvl, testSlot;
    autoPickSlot(vehicleType, category, testLvl, testSlot);
    if (testLvl == -1) {
        cout << "\n No available slot to reserve for a " << TYPE_NAMES[vehicleType]
             << " (" << CATEGORY_NAMES[category] << "). \n";
        offerWaitingList(plate, vehicleType, category);
        return;
    }

    cout << "\nHold the slot for:\n";
    for (int i = 0; i < NUM_HOLD_OPTIONS; i++) {
        cout << "  [" << (i + 1) << "] " << HOLD_OPTIONS[i] << " minutes\n";
    }
    int holdMinutes = HOLD_OPTIONS[getInt("Enter choice: ", 1, NUM_HOLD_OPTIONS) - 1];

    int lvl = -1, slot = -1;
    if (!selectSlot(vehicleType, category, lvl, slot)) {
        cout << "\nReservation cancelled.\n";
        return;
    }

    time_t now = getNow();
    time_t expires = now + (time_t)(holdMinutes * 60);

    cout << "\n--- Reservation Summary ---\n";
    cout << "  Location     : " << locationText(lvl, slot) << "\n";
    cout << "  Plate Number : " << plate << "\n";
    cout << "  Vehicle Type : " << TYPE_NAMES[vehicleType] << "\n";
    cout << "  Category     : " << CATEGORY_NAMES[category] << "\n";
    cout << "  Reserved By  : " << reservedBy << "\n";
    cout << "  Held Until   : " << formatTime(expires) << " (" << holdMinutes << " min)\n";

    if (!confirmAction("\nDo you want to proceed with this reservation?")) {
        cout << "\nReservation cancelled.\n";
        return;
    }

    lot[lvl][slot].reservation.plateNumber  = plate;
    lot[lvl][slot].reservation.reservedBy   = reservedBy;
    lot[lvl][slot].reservation.vehicleType  = vehicleType;
    lot[lvl][slot].reservation.category     = category;
    lot[lvl][slot].reservation.reserveTime  = formatTime(now);
    lot[lvl][slot].reservation.expiresAt    = formatTime(expires);
    lot[lvl][slot].reservation.expiresAtRaw = expires;
    lot[lvl][slot].status = RESERVED;

    removeFromWaiting(plate);
    reservationsMade++;
    addHistory("RESERVE", plate, slotLabel(lvl, slot), reservedBy);

    cout << "\n==================================\n";
    cout << "       SLOT RESERVED SUCCESSFULLY!\n";
    cout << "==================================\n";
    cout << "  Location     : " << locationText(lvl, slot) << "\n";
    cout << "  Plate Number : " << plate << "\n";
    cout << "  Reserved By  : " << reservedBy << "\n";
    cout << "  Held Until   : " << lot[lvl][slot].reservation.expiresAt << "\n";
    cout << "==================================\n";
    cout << "  The slot is released automatically if the vehicle does not arrive in time.\n";
}

//  OPTION 4: CANCEL RESERVATION
void cancelReservation() {
    cout << "\n==================================\n";
    cout << "        CANCEL RESERVATION\n";
    cout << "==================================\n";

    string plate = readPlate("\nEnter Plate Number of the reservation (0 to cancel): ");
    if (plate == "") {
        cout << "\nCancellation aborted.\n";
        return;
    }

    int lvl, slot;
    if (!findReservationByPlate(plate, lvl, slot)) {
        cout << "\n No reservation found for plate '" << plate << "'. \n";
        return;
    }

    printReservationDetails(lvl, slot);

    if (!confirmAction("\nConfirm cancellation of this reservation?")) {
        cout << "\nCancellation aborted.\n";
        return;
    }

    string reservedBy = lot[lvl][slot].reservation.reservedBy;
    addHistory("CANCEL-RESERVE", plate, slotLabel(lvl, slot), reservedBy);

    clearReservation(lvl, slot);
    lot[lvl][slot].status = AVAILABLE;
    reservationsCancelled++;

    cout << "\nReservation cancelled. " << locationText(lvl, slot) << " is now AVAILABLE.\n";
    notifyWaitingList(lvl, slot);
}

//  OPTION 5: SEARCH VEHICLE
void searchVehicle() {
    cout << "\n==================================\n";
    cout << "           SEARCH VEHICLE\n";
    cout << "==================================\n";
    cout << "\nSearch by:\n";
    cout << "  [1] Plate Number (full or partial)\n";
    cout << "  [2] Driver / Reserved-By Name (full or partial)\n";
    cout << "  [3] Ticket Number\n";
    cout << "  [4] Vehicle Type (list)\n";
    cout << "  [0] Back\n";
    int choice = getInt("Enter choice: ", 0, 4);
    if (choice == 0) {
        return;
    }

    int found = 0;

    if (choice == 1 || choice == 2) {
        string key;
        if (choice == 1) {
            key = readKey("Enter plate number, full or partial (0 to cancel): ", true);
        } else {
            key = readKey("Enter name, full or partial (0 to cancel): ", false);
        }
        if (key == "") {
            cout << "\nSearch cancelled.\n";
            return;
        }
        for (int lvl = 0; lvl < LEVELS; lvl++) {
            for (int s = 0; s < SLOTS_PER_LEVEL; s++) {
                if (lot[lvl][s].status == OCCUPIED) {
                    string text = (choice == 1) ? lot[lvl][s].vehicle.plateNumber
                                                : lot[lvl][s].vehicle.driverName;
                    if (containsText(text, key)) {
                        printVehicleDetails(lvl, s);
                        found++;
                    }
                } else if (lot[lvl][s].status == RESERVED) {
                    string text = (choice == 1) ? lot[lvl][s].reservation.plateNumber
                                                : lot[lvl][s].reservation.reservedBy;
                    if (containsText(text, key)) {
                        printReservationDetails(lvl, s);
                        found++;
                    }
                }
            }
        }
    } else if (choice == 3) {
        int ticket = readTicket("Enter Ticket Number (example T-0001, 0 to cancel): ");
        if (ticket == 0) {
            cout << "\nSearch cancelled.\n";
            return;
        }
        int lvl, slot;
        if (findVehicleByTicket(ticket, lvl, slot)) {
            printVehicleDetails(lvl, slot);
            found = 1;
        }
    } else {
        int type = chooseVehicleType();
        cout << "\n  Parked vehicles of type: " << TYPE_NAMES[type] << "\n\n";
        printParkedHeader();
        for (int lvl = 0; lvl < LEVELS; lvl++) {
            for (int s = 0; s < SLOTS_PER_LEVEL; s++) {
                if (lot[lvl][s].status == OCCUPIED &&
                    lot[lvl][s].vehicle.vehicleType == type) {
                    printParkedRow(lvl, s);
                    found++;
                }
            }
        }
    }

    if (found == 0) {
        cout << "\n No record found. \n";
    } else {
        cout << "\n  Total records found: " << found << "\n";
    }
}

//  OPTION 6: PARKING LAYOUT
void printLevel(int level) {
    cout << "\n  +------------- LEVEL " << (level + 1) << " -------------+\n";
    cout << "  ";
    for (int s = 0; s < SLOTS_PER_LEVEL; s++) {
        if (s % 5 == 0 && s != 0) {
            cout << "\n  ";
        }
        char mark = ' ';
        if (lot[level][s].status == OCCUPIED) {
            mark = 'X';
        } else if (lot[level][s].status == RESERVED) {
            mark = 'R';
        }
        cout << "[" << mark << "]" << ZONE_LETTERS[lot[level][s].zone]
             << twoDigits(s + 1) << " ";
    }
    cout << "\n";
}

void printLayoutGrid() {
    cout << "\n  Status: [ ]=Vacant  [X]=Parked  [R]=Reserved\n";
    cout << "  Zones : G=General  P=PWD/Senior  E=Ambulance/Emergency\n";
    cout << "          S=Staff/Doctor  M=Motorcycle\n";
    for (int lvl = 0; lvl < LEVELS; lvl++) {
        printLevel(lvl);
    }
}

void printParkingLayout() {
    cout << "\n==================================================\n";
    cout << "          UNCIANO HOSPITAL - PARKING LAYOUT\n";
    cout << "==================================================\n";
    printLayoutGrid();

    cout << "\n--------------------------------------------------\n";
    cout << "  DETAILS BY LEVEL:\n";
    for (int lvl = 0; lvl < LEVELS; lvl++) {
        int vac = 0, park = 0, res = 0;
        for (int s = 0; s < SLOTS_PER_LEVEL; s++) {
            if (lot[lvl][s].status == AVAILABLE) vac++;
            else if (lot[lvl][s].status == OCCUPIED) park++;
            else res++;
        }
        cout << "  Level " << (lvl + 1) << ":  Vacant=" << vac
             << "  Parked=" << park << "  Reserved=" << res << "\n";
    }
    cout << "==================================================\n";
}

//  OPTION 7: LIST PARKED VEHICLES (SORTED)
// Decides if vehicle 'a' should come before vehicle 'b'.
// sortKey: 1 = level/slot, 2 = plate, 3 = time in (oldest first), 4 = vehicle type
bool isBefore(Location a, Location b, int sortKey) {
    Vehicle va = lot[a.level][a.slot].vehicle;
    Vehicle vb = lot[b.level][b.slot].vehicle;

    if (sortKey == 2) {
        if (va.plateNumber != vb.plateNumber) {
            return va.plateNumber < vb.plateNumber;
        }
    } else if (sortKey == 3) {
        if (va.timeInRaw != vb.timeInRaw) {
            return va.timeInRaw < vb.timeInRaw;
        }
    } else if (sortKey == 4) {
        if (va.vehicleType != vb.vehicleType) {
            return va.vehicleType < vb.vehicleType;
        }
    }
    // tie-breaker (and sortKey 1): by level, then slot
    if (a.level != b.level) {
        return a.level < b.level;
    }
    return a.slot < b.slot;
}

// Selection sort
void sortLocations(Location list[], int n, int sortKey) {
    for (int i = 0; i < n - 1; i++) {
        int best = i;
        for (int j = i + 1; j < n; j++) {
            if (isBefore(list[j], list[best], sortKey)) {
                best = j;
            }
        }
        if (best != i) {
            Location temp = list[i];
            list[i] = list[best];
            list[best] = temp;
        }
    }
}

int collectParked(Location list[]) {
    int n = 0;
    for (int lvl = 0; lvl < LEVELS; lvl++) {
        for (int s = 0; s < SLOTS_PER_LEVEL; s++) {
            if (lot[lvl][s].status == OCCUPIED) {
                list[n].level = lvl;
                list[n].slot = s;
                n++;
            }
        }
    }
    return n;
}

void listParkedVehicles() {
    cout << "\n==================================\n";
    cout << "       PARKED VEHICLES LIST\n";
    cout << "==================================\n";

    Location list[TOTAL_SLOTS];
    int n = collectParked(list);
    if (n == 0) {
        cout << "\n  (No vehicles currently parked)\n";
        return;
    }

    cout << "\nSort by:\n";
    cout << "  [1] Level / Slot\n";
    cout << "  [2] Plate Number (A-Z)\n";
    cout << "  [3] Time In (oldest first)\n";
    cout << "  [4] Vehicle Type\n";
    int sortKey = getInt("Enter choice: ", 1, 4);
    sortLocations(list, n, sortKey);

    cout << "\n";
    printParkedHeader();
    for (int i = 0; i < n; i++) {
        printParkedRow(list[i].level, list[i].slot);
    }
    cout << "  " << string(91, '-') << "\n";
    cout << "  Total parked: " << n << "     (* = overstay, over "
         << (OVERSTAY_MINUTES / 60) << " hours)\n";

    bool hasRes = false;
    for (int lvl = 0; lvl < LEVELS; lvl++) {
        for (int s = 0; s < SLOTS_PER_LEVEL; s++) {
            if (lot[lvl][s].status == RESERVED) {
                if (!hasRes) {
                    cout << "\n  RESERVED SLOTS:\n";
                    cout << "  " << pad("Slot", 7) << pad("Plate", 10) << pad("Reserved By", NAME_WIDTH)
                         << "Expires At\n";
                    cout << "  " << string(65, '-') << "\n";
                    hasRes = true;
                }
                cout << "  " << pad(slotLabel(lvl, s), 7)
                     << pad(lot[lvl][s].reservation.plateNumber, 10)
                     << pad(lot[lvl][s].reservation.reservedBy, NAME_WIDTH)
                     << lot[lvl][s].reservation.expiresAt << "\n";
            }
        }
    }
    if (!hasRes) {
        cout << "\n  (No slots currently reserved)\n";
    }
}

//  OPTION 8: MOVE / EDIT VEHICLE
void editOrMoveVehicle() {
    cout << "\n==================================\n";
    cout << "        MOVE / EDIT VEHICLE\n";
    cout << "==================================\n";

    string plate = readPlate("\nEnter Plate Number of the parked vehicle (0 to cancel): ");
    if (plate == "") {
        cout << "\nCancelled.\n";
        return;
    }

    int lvl, slot;
    if (!findVehicleByPlate(plate, lvl, slot)) {
        cout << "\n Vehicle '" << plate << "' is NOT currently parked. \n";
        return;
    }

    printVehicleDetails(lvl, slot);

    cout << "\nWhat do you want to do?\n";
    cout << "  [1] Move to another slot\n";
    cout << "  [2] Edit plate number\n";
    cout << "  [3] Edit driver's name\n";
    cout << "  [4] Change vehicle type\n";
    cout << "  [5] Change driver category\n";
    cout << "  [0] Cancel\n";
    int choice = getInt("Enter choice: ", 0, 5);

    Vehicle v = lot[lvl][slot].vehicle;

    if (choice == 0) {
        cout << "\nCancelled.\n";

    } else if (choice == 1) {
        int newLvl, newSlot;
        if (!selectSlot(v.vehicleType, v.category, newLvl, newSlot)) {
            cout << "\nMove cancelled.\n";
            return;
        }
        cout << "\nMove " << plate << " from " << slotLabel(lvl, slot)
             << " to " << slotLabel(newLvl, newSlot) << "\n";
        if (!confirmAction("Confirm move?")) {
            cout << "\nMove cancelled.\n";
            return;
        }
        lot[newLvl][newSlot].vehicle = lot[lvl][slot].vehicle;
        lot[newLvl][newSlot].status = OCCUPIED;
        clearVehicle(lvl, slot);
        lot[lvl][slot].status = AVAILABLE;

        addHistory("MOVE", plate, slotLabel(lvl, slot) + ">" + slotLabel(newLvl, newSlot),
                   v.driverName);
        cout << "\nVehicle moved to " << locationText(newLvl, newSlot) << ".\n";
        notifyWaitingList(lvl, slot);

    } else if (choice == 2) {
        string newPlate = readPlate("Enter the CORRECT plate number (0 to cancel): ");
        if (newPlate == "") {
            cout << "\nCancelled.\n";
            return;
        }
        if (newPlate == plate) {
            cout << "\nThat is the same plate number. No changes made.\n";
            return;
        }
        int dl, ds;
        if (findVehicleByPlate(newPlate, dl, ds) || findReservationByPlate(newPlate, dl, ds)) {
            cout << "\n Plate '" << newPlate << "' is already used by another record! \n";
            return;
        }
        if (!confirmAction("Change plate " + plate + " to " + newPlate + "?")) {
            cout << "\nCancelled.\n";
            return;
        }
        lot[lvl][slot].vehicle.plateNumber = newPlate;
        addHistory("EDIT", newPlate, slotLabel(lvl, slot), v.driverName);
        cout << "\nPlate number updated.\n";

    } else if (choice == 3) {
        string newName = readName("Enter the correct driver's name: ");
        if (!confirmAction("Change driver name to '" + newName + "'?")) {
            cout << "\nCancelled.\n";
            return;
        }
        lot[lvl][slot].vehicle.driverName = newName;
        addHistory("EDIT", plate, slotLabel(lvl, slot), newName);
        cout << "\nDriver name updated.\n";

    } else if (choice == 4) {
        int newType = chooseVehicleType();
        if (newType == v.vehicleType) {
            cout << "\nThat is already the vehicle type. No changes made.\n";
            return;
        }
        if (!canUse(lot[lvl][slot].zone, newType, v.category)) {
            cout << "\n*** A " << TYPE_NAMES[newType] << " cannot stay in the "
                 << ZONE_NAMES[lot[lvl][slot].zone]
                 << " zone. Move the vehicle first or choose another type. ***\n";
            return;
        }
        if (!confirmAction("Change vehicle type to " + TYPE_NAMES[newType] + "?")) {
            cout << "\nCancelled.\n";
            return;
        }
        lot[lvl][slot].vehicle.vehicleType = newType;
        addHistory("EDIT", plate, slotLabel(lvl, slot), v.driverName);
        cout << "\nVehicle type updated.\n";

    } else {
        int newCat = chooseCategory();
        if (newCat == v.category) {
            cout << "\nThat is already the category. No changes made.\n";
            return;
        }
        if (!canUse(lot[lvl][slot].zone, v.vehicleType, newCat)) {
            cout << "\n*** A " << CATEGORY_NAMES[newCat] << " driver cannot stay in the "
                 << ZONE_NAMES[lot[lvl][slot].zone]
                 << " zone. Move the vehicle first or choose another category. ***\n";
            return;
        }
        if (!confirmAction("Change category to " + CATEGORY_NAMES[newCat] + "?")) {
            cout << "\nCancelled.\n";
            return;
        }
        lot[lvl][slot].vehicle.category = newCat;
        addHistory("EDIT", plate, slotLabel(lvl, slot), v.driverName);
        cout << "\nCategory updated.\n";
    }
}

//  OPTION 9: SLOT SUMMARY
void displaySlotSummary() {
    int vacant   = countByStatus(AVAILABLE);
    int parked   = countByStatus(OCCUPIED);
    int reserved = countByStatus(RESERVED);

    cout << "\n==================================\n";
    cout << "           SLOT SUMMARY\n";
    cout << "==================================\n";
    cout << "  Total Slots     : " << TOTAL_SLOTS << " (" << LEVELS << " Levels x "
         << SLOTS_PER_LEVEL << " slots)\n";
    cout << "  Vacant          : " << vacant << "\n";
    cout << "  Parked          : " << parked << "\n";
    cout << "  Reserved        : " << reserved << "\n";
    cout << "  ------------------------------------\n";
    cout << "  Occupancy Rate  : " << percentText(parked * 100.0 / TOTAL_SLOTS)
         << "   (parked only)\n";
    cout << "  Utilization     : " << percentText((parked + reserved) * 100.0 / TOTAL_SLOTS)
         << "   (parked + reserved)\n";

    cout << "\n  BY ZONE:\n";
    cout << "  " << pad("Zone", 22) << pad("Total", 7) << pad("Vacant", 8)
         << pad("Parked", 8) << "Reserved\n";
    cout << "  " << string(52, '-') << "\n";
    for (int z = 0; z < NUM_ZONES; z++) {
        int v = countZoneStatus(z, AVAILABLE);
        int p = countZoneStatus(z, OCCUPIED);
        int r = countZoneStatus(z, RESERVED);
        cout << "  " << pad(ZONE_NAMES[z], 22) << pad(intToString(v + p + r), 7)
             << pad(intToString(v), 8) << pad(intToString(p), 8) << r << "\n";
    }
    cout << "==================================\n";
}

//  OPTION 11: PARKING RATES AND ZONE RULES
void displayRates() {
    cout << "\n==================================================\n";
    cout << "          PARKING RATES & ZONE RULES\n";
    cout << "==================================================\n";
    cout << "\n  PARKING RATES (PHP)\n";
    cout << "  " << pad("Vehicle", 14) << pad("First " + intToString(BASE_HOURS) + " hours", 14)
         << "Each extra hour\n";
    cout << "  " << string(44, '-') << "\n";
    for (int i = 0; i < NUM_TYPES; i++) {
        cout << "  " << pad(TYPE_NAMES[i], 14) << pad(intToString(BASE_FEE[i]), 14)
             << EXTRA_HOUR_FEE[i] << "\n";
    }
    cout << "\n  Note: Any part of an hour counts as a full hour (minimum 1 hour).\n";
    cout << "  * PWD/Senior: " << PWD_DISCOUNT_PERCENT << "% discount.\n";
    cout << "  * Ambulance/Emergency: FREE (Admin approval needed at exit).\n";
    cout << "  * Lost ticket: + PHP " << LOST_TICKET_FEE
         << " (driver name is verified).\n";

    cout << "\n  ZONE RULES\n";
    cout << "  * General (G)           : any car, SUV, or van.\n";
    cout << "  * PWD/Senior (P)        : PWD/Senior drivers only.\n";
    cout << "  * Ambulance/Emergency (E): ambulance/emergency only.\n";
    cout << "  * Staff/Doctor (S)      : staff and doctors only.\n";
    cout << "  * Motorcycle (M)        : motorcycles only (and motorcycles\n"
         << "                            may park only here).\n";
    cout << "  * Special drivers use their own zone first, then General.\n";

    cout << "\n  RESERVATIONS\n";
    cout << "  * Held for ";
    for (int i = 0; i < NUM_HOLD_OPTIONS; i++) {
        cout << HOLD_OPTIONS[i];
        if (i < NUM_HOLD_OPTIONS - 1) cout << "/";
    }
    cout << " minutes, then released automatically.\n";
    cout << "  * Maximum " << MAX_RESERVATIONS << " reservations at a time.\n";
    cout << "==================================================\n";
}

//  OPTION 12: HISTORY LOG (ADMIN)
void displayHistory() {
    if (!requireAdmin()) {
        return;
    }

    cout << "\n==================================================\n";
    cout << "              PARKING HISTORY LOG\n";
    cout << "==================================================\n";

    if (historyCount == 0) {
        cout << "\n  No history records yet.\n";
        return;
    }

    cout << "\nFilter:\n";
    cout << "  [1] All records\n";
    cout << "  [2] By plate number (full or partial)\n";
    cout << "  [3] By action (example: PARK, RESERVE, MOVE, EDIT, WAIT)\n";
    cout << "  [4] Latest 10 records\n";
    int filter = getInt("Enter choice: ", 1, 4);

    string key = "";
    if (filter == 2) {
        key = readKey("Enter plate number (0 to cancel): ", true);
    } else if (filter == 3) {
        key = readKey("Enter action keyword (0 to cancel): ", false);
    }
    if ((filter == 2 || filter == 3) && key == "") {
        cout << "\nCancelled.\n";
        return;
    }

    cout << "\n  " << pad("#", 6) << pad("ACTION", 17) << pad("PLATE", 10)
         << pad("SLOT", 14) << pad("PERSON", NAME_WIDTH) << "TIMESTAMP\n";
    cout << "  " << string(95, '-') << "\n";

    int shown = 0;
    for (int i = historyCount - 1; i >= 0; i--) {
        bool match = true;
        if (filter == 2) {
            match = containsText(history[i].plateNumber, key);
        } else if (filter == 3) {
            match = containsText(history[i].action, key);
        } else if (filter == 4) {
            match = (shown < 10);
        }
        if (match) {
            cout << "  " << pad(intToString(historyDropped + i + 1), 6)
                 << pad(history[i].action, 17)
                 << pad(history[i].plateNumber, 10)
                 << pad(history[i].location, 14)
                 << pad(history[i].person, NAME_WIDTH)
                 << history[i].timestamp << "\n";
            shown++;
        }
    }
    cout << "  " << string(95, '-') << "\n";
    cout << "  Records shown: " << shown << "   (stored: " << historyCount
         << " of " << MAX_HISTORY << ")\n";
    if (historyDropped > 0) {
        cout << "  Note: " << historyDropped
             << " oldest record(s) were removed because the log was full.\n";
    }
}

//  OPTION 13: REPORTS (ADMIN)
void displayReports() {
    if (!requireAdmin()) {
        return;
    }

    cout << "\n==================================================\n";
    cout << "                 SESSION REPORT\n";
    cout << "==================================================\n";
    cout << "  Generated: " << getCurrentTime() << "\n";

    cout << "\n  VEHICLES\n";
    cout << "  Total vehicles parked     : " << totalParked << "\n";
    cout << "  Total vehicles exited     : " << totalExited << "\n";
    cout << "  Currently parked          : " << countByStatus(OCCUPIED) << "\n";
    cout << "  Peak parked at one time   : " << peakParked << "\n";
    if (totalExited > 0) {
        cout << "  Average stay              : "
             << formatDuration(totalMinutesParked / totalExited) << "\n";
    } else {
        cout << "  Average stay              : N/A\n";
    }
    cout << "  Overstaying right now     : " << countOverstay() << "\n";

    cout << "\n  RESERVATIONS\n";
    cout << "  Made                      : " << reservationsMade << "\n";
    cout << "  Used (vehicle arrived)    : " << reservationsUsed << "\n";
    cout << "  Cancelled                 : " << reservationsCancelled << "\n";
    cout << "  Expired (no-show)         : " << reservationsExpired << "\n";
    cout << "  Active now                : " << countByStatus(RESERVED) << "\n";

    cout << "\n  OTHER\n";
    cout << "  Lost tickets processed    : " << lostTicketsCount << "\n";
    cout << "  Waiting list now          : " << waitingCount << "\n";

    int busiest = -1;
    int most = 0;
    for (int lvl = 0; lvl < LEVELS; lvl++) {
        if (parksPerLevel[lvl] > most) {
            most = parksPerLevel[lvl];
            busiest = lvl;
        }
    }
    if (busiest == -1) {
        cout << "  Busiest level            : N/A\n";
    } else {
        cout << "  Busiest level            : Level " << (busiest + 1)
             << " (" << most << " vehicles)\n";
    }

    cout << "\n  REVENUE BY VEHICLE TYPE (PHP)\n";
    cout << "  " << pad("Type", 14) << pad("Vehicles Served", 18) << "Revenue\n";
    cout << "  " << string(44, '-') << "\n";
    for (int t = 0; t < NUM_TYPES; t++) {
        cout << "  " << pad(TYPE_NAMES[t], 14) << pad(intToString(servedByType[t]), 18)
             << revenueByType[t] << "\n";
    }
    cout << "  " << string(44, '-') << "\n";
    cout << "  " << pad("TOTAL", 14) << pad(intToString(totalExited), 18)
         << totalRevenue << "\n";
    cout << "==================================================\n";
}
