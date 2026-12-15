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
    r.slots = MaskForRange(22 * 60, 2 * 60);
    assert(ParseTimes(L"22:00, 23:30, 00:30, 01:20, 02:00", r));
    assert(NextReminder(r, At(7,23,31)) == At(8,0,30));
    assert(NextReminder(r, At(8,0,30)) == At(8,1,20));
    assert(NextReminder(r, At(8,1,20)) == At(14,22,0));
    assert(IsActive(r, At(8,1,59)) && !IsActive(r, At(8,2,0)));
    assert(!IsActive(r, At(7,1,0)));
    r.fixed = false;
    assert(NextReminder(r, At(8,0,0)) == At(8,0,15));
    r.slots = MaskForRange(0, 0); r.interval = 1;
    assert(IsActive(r, At(7,23,59)) && !IsActive(r, At(8,0,0)));
    assert(NextReminder(r, At(7,23,59)) == At(14,0,0));
    r.weekdays = 0;
    Rule multi;
    multi.weekdays = 1;
    multi.fixed = true;
    multi.count = 2;
    multi.times[0] = 600;
    multi.times[1] = 840;
    multi.slots = MaskForRange(540, 720) | MaskForRange(780, 1080);
    assert(InWindow(multi, 600) && InWindow(multi, 840) && !InWindow(multi, 750));
    assert(NextReminder(multi, At(7,9,0)) == At(7,10,0));
    assert(NextReminder(multi, At(7,10,0)) == At(7,14,0));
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
    // 30 minute granularity: one half hour block can be selected on its own.
    assert(MaskForRange(9 * 60 + 30, 10 * 60) == (uint64_t(1) << 19));
    assert(MaskForRange(9 * 60, 18 * 60) == Rule{}.slots);
    Rule half;
    half.weekdays = 127;
    half.slots = 0;
    SetSlot(half, 37, true); // 18:30-19:00
    assert(InWindow(half, 18 * 60 + 30) && !InWindow(half, 18 * 60 + 29));
    SetSlot(half, 37, false);
    assert(!InWindow(half, 18 * 60 + 30));
    puts("Schedule, weekday ownership, boundaries and input parsing passed.");
}
