#pragma once
#include <string>
#include <vector>
#include <map>
using namespace std;

// ── Attendance Code ─────────────────────────────────────────────
struct AttendanceCode {
    string code;          // 6-digit random code
    string faculty;       // who generated it
    string subject;
    string room;
    string date;          // YYYY-MM-DD
    string timeSlot;
    long long expiresAt;  // Unix timestamp (generated + 120s)
};

// ── Attendance Record ───────────────────────────────────────────
struct AttendanceRecord {
    string date;
    string subject;
    string room;
    string faculty;
    string studentUser;
    string studentIp;
    string timeMarked;
};

// ── Room Booking ────────────────────────────────────────────────
struct RoomBooking {
    string bookingId;
    string faculty;
    string room;
    string date;
    string timeSlot;
    string reason;        // e.g. "Extra Class", "Seminar"
    string status;        // "booked" | "cancelled"
};

extern const string ATTENDANCE_FILE;
extern const string CODES_FILE;
extern const string BOOKINGS_FILE;

// Attendance code management
string generateAttendanceCode(const string& faculty, const string& subject,
                               const string& room, const string& date,
                               const string& timeSlot);

AttendanceCode* getActiveCode(const string& code);
void expireCodes();

// Attendance recording
bool markAttendance(const string& code, const string& studentUser,
                    const string& studentIp, string& errorMsg);

vector<AttendanceRecord> loadAttendance();
vector<AttendanceRecord> getAttendanceBySubject(const string& subject,
                                                 const string& faculty);
vector<AttendanceRecord> getAttendanceByStudent(const string& student);

// Room bookings
string bookRoom(const string& faculty, const string& room,
                const string& date, const string& timeSlot,
                const string& reason);

bool cancelBooking(const string& bookingId, const string& faculty);
vector<RoomBooking> loadBookings();
vector<RoomBooking> getBookingsByFaculty(const string& faculty);
bool isRoomBooked(const string& room, const string& date,
                  const string& timeSlot);
