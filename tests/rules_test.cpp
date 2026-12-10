#include "../src/rules.h"
#include <cassert>
#include <cstdio>

static time_t At(int day, int hour, int minute, int second = 0) {
    tm t{};
    t.tm_year = 2026 - 1900;
    t.tm_mon = 11;
    t.tm_mday = day; // December 7, 2026 is Monday.
    t.tm_hour = hour;
    t.tm_min = minute;
    t.tm_sec = second;
    t.tm_isdst = -1;
    return mktime(&t);
}

int main() {
    Rule r;
    int m = 0;
    assert(ParseClock(L" 9：05 ", m) && m == 545);
    assert(!ParseClock(L"09:5", m) && !ParseClock(L"24:00", m));
    assert(!ParseClock(L"09:00!", m) && !ParseClock(L"12:60", m));
    assert(ParseTimes(L"14:30，9：05、14:30; 12:00", r));
    assert(r.count == 3 && r.times[0] == 545 && r.times[2] == 870);
    assert(!ParseTimes(L"9:05, 25:00", r) && r.count == 3);
    assert(!ParseTimes(L" ；", r));
    assert(NextReminder(r, At(7,8,59,59)) == At(7,9,0));
    assert(NextReminder(r, At(7,9,0)) == At(7,9,45));
    assert(NextReminder(r, At(7,20,59)) == At(8,9,0));
    r.fixed = true;
    r.weekdays = 1;
    assert(NextReminder(r, At(7,9,5)) == At(7,12,0));
    assert(NextReminder(r, At(7,14,30)) == At(14,9,5));
    r.start = 22 * 60; r.end = 2 * 60;
    assert(ParseTimes(L"22:00, 23:30, 00:30, 01:20, 02:00", r));
    assert(NextReminder(r, At(7,23,31)) == At(8,0,30));
    assert(NextReminder(r, At(8,0,30)) == At(8,1,20));
    assert(NextReminder(r, At(8,1,20)) == At(14,22,0));
    assert(IsActive(r, At(8,1,59)) && !IsActive(r, At(8,2,0)));
    assert(!IsActive(r, At(7,1,0)));
    r.fixed = false;
    assert(NextReminder(r, At(8,0,0)) == At(8,0,15));
    r.start = 0; r.end = 0; r.interval = 1;
    assert(IsActive(r, At(7,23,59)) && !IsActive(r, At(8,0,0)));
    assert(NextReminder(r, At(7,23,59)) == At(14,0,0));
    r.weekdays = 0;
    assert(NextReminder(r, At(7,9,0)) == 0);
    Rule combined[2]{};
    combined[0].weekdays = 31;
    combined[1].fixed = true;
    combined[1].weekdays = 96;
    assert(ParseTimes(L"11:10", combined[1]));
    assert(NextReminder(combined, 2, At(11,20,59)) == At(12,11,10));
    assert(NextReminder(combined, 2, At(13,11,10)) == At(14,9,0));
    combined[1] = combined[0];
    assert(NextReminder(combined, 2, At(7,9,0)) == At(7,9,45));
    puts("Schedule, weekday ownership, boundaries and input parsing passed.");
}
