#include "attendance.h"
#include <fstream>
#include <sstream>
#include <chrono>
#include <ctime>
#include <algorithm>
#include <random>
#include <iomanip>
#include <iostream>

const string ATTENDANCE_FILE = "data/attendance.txt";
const string CODES_FILE      = "data/attendance_codes.txt";
const string BOOKINGS_FILE   = "data/bookings.txt";

// In-memory active codes (cleared on restart, short-lived anyway)
static map<string, AttendanceCode> activeCodes;

// ── Time helpers ────────────────────────────────────────────────

static long long nowUnix() {
    return (long long)chrono::duration_cast<chrono::seconds>(
        chrono::system_clock::now().time_since_epoch()).count();
}

static string currentDate() {
    auto t  = chrono::system_clock::now();
    time_t tt = chrono::system_clock::to_time_t(t);
    char buf[16];
    strftime(buf, sizeof(buf), "%Y-%m-%d", localtime(&tt));
    return string(buf);
}

static string currentTime() {
    auto t  = chrono::system_clock::now();
    time_t tt = chrono::system_clock::to_time_t(t);
    char buf[10];
    strftime(buf, sizeof(buf), "%H:%M:%S", localtime(&tt));
    return string(buf);
}

// ── Code Generation ─────────────────────────────────────────────

string generateAttendanceCode(const string& faculty, const string& subject,
                               const string& room, const string& date,
                               const string& timeSlot) {
    // Expire any stale codes first
    expireCodes();

    // Generate 6-character alphanumeric code
    static const char charset[] = "ABCDEFGHJKLMNPQRSTUVWXYZ23456789";
    random_device rd;
    mt19937 gen(rd());
    uniform_int_distribution<> dis(0, sizeof(charset) - 2);

    string code;
    for (int i = 0; i < 6; i++) code += charset[dis(gen)];

    AttendanceCode ac;
    ac.code      = code;
    ac.faculty   = faculty;
    ac.subject   = subject;
    ac.room      = room;
    ac.date      = date.empty() ? currentDate() : date;
    ac.timeSlot  = timeSlot;
    ac.expiresAt = nowUnix() + 120; // valid 2 minutes

    activeCodes[code] = ac;

    // Persist to codes file for audit (optional)
    ofstream f(CODES_FILE, ios::app);
    f << code << "|" << faculty << "|" << subject << "|"
      << room << "|" << ac.date << "|" << timeSlot << "|"
      << ac.expiresAt << "\n";

    return code;
}

void expireCodes() {
    long long now = nowUnix();
    for (auto it = activeCodes.begin(); it != activeCodes.end(); ) {
        if (it->second.expiresAt < now)
            it = activeCodes.erase(it);
        else
            ++it;
    }
}

AttendanceCode* getActiveCode(const string& code) {
    expireCodes();
    auto it = activeCodes.find(code);
    if (it == activeCodes.end()) return nullptr;
    return &it->second;
}

// ── Mark Attendance ─────────────────────────────────────────────

// Returns prefix of IP (e.g., "192.168.1") to identify same network
static string ipPrefix(const string& ip) {
    // Support IPv4: take first 3 octets
    size_t lastDot = ip.rfind('.');
    if (lastDot != string::npos) return ip.substr(0, lastDot);
    // For loopback / IPv6 just return as-is
    return ip;
}

bool markAttendance(const string& code, const string& studentUser,
                    const string& studentIp, string& errorMsg) {
    expireCodes();

    auto* ac = getActiveCode(code);
    if (!ac) {
        errorMsg = "Invalid or expired code. Codes are valid for 2 minutes only.";
        return false;
    }

    // Load existing attendance to check duplicates
    auto records = loadAttendance();

    // Rule 1: One attendance per student username per subject per date
    for (auto& r : records) {
        if (r.studentUser == studentUser &&
            r.subject     == ac->subject &&
            r.date        == ac->date) {
            errorMsg = "Attendance already marked for this subject today.";
            return false;
        }
    }

    // Rule 2: One attendance per IP address per subject per date
    // This means one attendance per physical device (phone/laptop) on the WiFi
    // Two different students cannot mark attendance from the same device
    for (auto& r : records) {
        if (r.studentIp == studentIp &&
            r.subject   == ac->subject &&
            r.date      == ac->date &&
            !studentIp.empty() &&
            studentIp != "127.0.0.1" &&
            studentIp != "::1") {
            errorMsg = "Attendance already marked from this device for this subject today. Each device can only mark attendance once.";
            return false;
        }
    }

    // Rule 3: Only campus/local-network devices allowed (same WiFi)
    // Allow: 192.168.x.x, 10.x.x.x, 172.16-31.x.x, localhost
    // Block: public internet IPs
    bool validNetwork = false;
    if (studentIp.find("127.") == 0 ||
        studentIp.find("10.")  == 0 ||
        studentIp.find("192.168.") == 0 ||
        studentIp.find("172.1") == 0 ||
        studentIp.find("172.2") == 0 ||
        studentIp.find("172.3") == 0 ||
        studentIp == "::1") {
        validNetwork = true;
    }
    if (!validNetwork) {
        errorMsg = "Attendance can only be marked from devices on the campus WiFi/network. You appear to be on an external network.";
        return false;
    }

    // Save record
    AttendanceRecord rec;
    rec.date        = ac->date;
    rec.subject     = ac->subject;
    rec.room        = ac->room;
    rec.faculty     = ac->faculty;
    rec.studentUser = studentUser;
    rec.studentIp   = studentIp;
    rec.timeMarked  = currentTime();

    ofstream f(ATTENDANCE_FILE, ios::app);
    f << rec.date        << "|"
      << rec.subject     << "|"
      << rec.room        << "|"
      << rec.faculty     << "|"
      << rec.studentUser << "|"
      << rec.studentIp   << "|"
      << rec.timeMarked  << "\n";

    return true;
}

// ── Load Attendance ─────────────────────────────────────────────

vector<AttendanceRecord> loadAttendance() {
    vector<AttendanceRecord> list;
    ifstream f(ATTENDANCE_FILE);
    string line;
    while (getline(f, line)) {
        if (line.empty()) continue;
        stringstream ss(line);
        AttendanceRecord r;
        getline(ss, r.date,        '|');
        getline(ss, r.subject,     '|');
        getline(ss, r.room,        '|');
        getline(ss, r.faculty,     '|');
        getline(ss, r.studentUser, '|');
        getline(ss, r.studentIp,   '|');
        getline(ss, r.timeMarked,  '|');
        list.push_back(r);
    }
    return list;
}

vector<AttendanceRecord> getAttendanceBySubject(const string& subject,
                                                 const string& faculty) {
    auto all = loadAttendance();
    vector<AttendanceRecord> result;
    for (auto& r : all)
        if (r.subject == subject && r.faculty == faculty)
            result.push_back(r);
    return result;
}

vector<AttendanceRecord> getAttendanceByStudent(const string& student) {
    auto all = loadAttendance();
    vector<AttendanceRecord> result;
    for (auto& r : all)
        if (r.studentUser == student)
            result.push_back(r);
    return result;
}

// ── Room Bookings ───────────────────────────────────────────────

static string makeBookingId() {
    long long t = nowUnix();
    random_device rd;
    mt19937 gen(rd());
    uniform_int_distribution<> dis(1000, 9999);
    return "BK" + to_string(t % 100000) + to_string(dis(gen));
}

string bookRoom(const string& faculty, const string& room,
                const string& date, const string& timeSlot,
                const string& reason) {

    // Check if already booked
    if (isRoomBooked(room, date, timeSlot)) return "";

    RoomBooking b;
    b.bookingId = makeBookingId();
    b.faculty   = faculty;
    b.room      = room;
    b.date      = date;
    b.timeSlot  = timeSlot;
    b.reason    = reason;
    b.status    = "booked";

    ofstream f(BOOKINGS_FILE, ios::app);
    f << b.bookingId << "|" << b.faculty << "|" << b.room << "|"
      << b.date << "|" << b.timeSlot << "|" << b.reason << "|"
      << b.status << "\n";

    return b.bookingId;
}

bool cancelBooking(const string& bookingId, const string& faculty) {
    auto list = loadBookings();
    bool found = false;
    ofstream f(BOOKINGS_FILE);
    for (auto& b : list) {
        if (b.bookingId == bookingId && b.faculty == faculty) {
            b.status = "cancelled";
            found = true;
        }
        f << b.bookingId << "|" << b.faculty << "|" << b.room << "|"
          << b.date << "|" << b.timeSlot << "|" << b.reason << "|"
          << b.status << "\n";
    }
    return found;
}

vector<RoomBooking> loadBookings() {
    vector<RoomBooking> list;
    ifstream f(BOOKINGS_FILE);
    string line;
    while (getline(f, line)) {
        if (line.empty()) continue;
        stringstream ss(line);
        RoomBooking b;
        getline(ss, b.bookingId, '|');
        getline(ss, b.faculty,   '|');
        getline(ss, b.room,      '|');
        getline(ss, b.date,      '|');
        getline(ss, b.timeSlot,  '|');
        getline(ss, b.reason,    '|');
        getline(ss, b.status,    '|');
        list.push_back(b);
    }
    return list;
}

vector<RoomBooking> getBookingsByFaculty(const string& faculty) {
    auto all = loadBookings();
    vector<RoomBooking> result;
    for (auto& b : all)
        if (b.faculty == faculty) result.push_back(b);
    return result;
}

bool isRoomBooked(const string& room, const string& date,
                  const string& timeSlot) {
    for (auto& b : loadBookings())
        if (b.room == room && b.date == date &&
            b.timeSlot == timeSlot && b.status == "booked")
            return true;
    return false;
}
