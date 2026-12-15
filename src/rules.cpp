#include "rules.h"

static bool Digit(wchar_t c) { return c >= L'0' && c <= L'9'; }
static bool Space(wchar_t c) { return c == L' ' || c == L'\t' || c == L'\r' || c == L'\n' || c == L'　'; }
static bool Separator(wchar_t c) {
    return c == L',' || c == L'，' || c == L'、' || c == L';' || c == L'；';
}

static bool ReadClock(const wchar_t*& p, int& result) {
    if (!Digit(*p)) return false;
    int hour = *p++ - L'0';
    if (Digit(*p)) hour = 10 * hour + (*p++ - L'0');
    if (*p != L':' && *p != L'：') return false;
    ++p;
    if (!Digit(p[0]) || !Digit(p[1])) return false;
    int minute = (p[0] - L'0') * 10 + p[1] - L'0';
    if (hour > 23 || minute > 59) return false;
    p += 2;
    result = hour * 60 + minute;
    return true;
}

bool ParseClock(const wchar_t* p, int& minutes) {
    while (Space(*p)) ++p;
    int value;
    if (!ReadClock(p, value)) return false;
    while (Space(*p)) ++p;
    if (*p) return false;
    minutes = value;
    return true;
}

bool ParseTimes(const wchar_t* p, Rule& rule) {
    int times[MaxTimes], count = 0;
    while (*p) {
        while (Space(*p) || Separator(*p)) ++p;
        if (!*p) break;
        int value;
        if (!ReadClock(p, value) || (*p && !Space(*p) && !Separator(*p))) return false;
        int i = 0;
        while (i < count && times[i] < value) ++i;
        if (i < count && times[i] == value) continue;
        if (count == MaxTimes) return false;
        for (int j = count; j > i; --j) times[j] = times[j - 1];
        times[i] = value;
        ++count;
    }
    if (!count) return false;
    for (int i = 0; i < count; ++i) rule.times[i] = times[i];
    rule.count = count;
    return true;
}

uint64_t MaskForRange(int startMinute, int endMinute) {
    startMinute = (startMinute % MinutesPerDay + MinutesPerDay) % MinutesPerDay;
    endMinute = (endMinute % MinutesPerDay + MinutesPerDay) % MinutesPerDay;
    if (startMinute == endMinute) return (uint64_t(1) << SlotsPerDay) - 1;
    int first = startMinute / 30;
    int last = endMinute == 0 ? SlotsPerDay : endMinute / 30;
    uint64_t mask = 0;
    if (last > first) {
        for (int i = first; i < last; ++i) mask |= uint64_t(1) << i;
    } else {
        for (int i = first; i < SlotsPerDay; ++i) mask |= uint64_t(1) << i;
        for (int i = 0; i < last; ++i) mask |= uint64_t(1) << i;
    }
    return mask;
}

bool InWindow(const Rule& r, int minute) {
    return SlotSelected(r, minute / 30);
}

// A selection that runs past midnight (22:00-02:00) still belongs to the day it
// started on. OwnerTail is the number of early morning half hours that continue
// a window opened the day before; zero means the day starts at midnight.
static int OwnerTail(const Rule& r) {
    if (!SlotSelected(r, SlotsPerDay - 1)) return 0;
    int tail = 0;
    while (tail < SlotsPerDay && SlotSelected(r, tail)) ++tail;
    return tail >= SlotsPerDay ? 0 : tail;
}

bool IsActive(const Rule& r, time_t when) {
    tm local{};
    if (localtime_s(&local, &when)) return false;
    int minute = local.tm_hour * 60 + local.tm_min;
    int slot = minute / 30;
    if (!SlotSelected(r, slot)) return false;
    int weekday = (local.tm_wday + 6) % 7;
    if (slot < OwnerTail(r)) weekday = (weekday + 6) % 7;
    return (r.weekdays & (1 << weekday)) != 0;
}

static time_t AtMinute(tm day, int minute) {
    day.tm_mday += minute / MinutesPerDay;
    int hour = minute % MinutesPerDay / 60;
    day.tm_hour = hour;
    day.tm_min = minute % 60;
    day.tm_sec = 0;
    day.tm_isdst = -1;
    time_t value = mktime(&day);
    return (day.tm_hour == hour && day.tm_min == minute % 60) ? value : -1;
}

time_t NextReminder(const Rule& r, time_t after) {
    tm current{};
    if (!r.weekdays || !r.slots || r.interval < 1 || localtime_s(&current, &after)) return 0;
    int minuteNow = current.tm_hour * 60 + current.tm_min;
    int tail = OwnerTail(r);
    for (int d = -1; d <= 14; ++d) {
        int weekday = (current.tm_wday + 6 + d + 7) % 7;
        tm day = current;
        day.tm_mday += d;
        auto owns = [&](int slot) {
            int owner = slot < tail ? (weekday + 6) % 7 : weekday;
            return (r.weekdays & (1 << owner)) != 0;
        };
        time_t earliest = 0;
        if (r.fixed) {
            for (int i = 0; i < r.count; ++i) {
                int minute = r.times[i];
                if (!SlotSelected(r, minute / 30) || !owns(minute / 30)) continue;
                time_t t = AtMinute(day, minute);
                if (t > after && (!earliest || t < earliest)) earliest = t;
            }
        } else {
            int head = SlotsPerDay;
            if (tail) {
                head = SlotsPerDay - 1;
                while (head > 0 && SlotSelected(r, head - 1)) --head;
            }
            auto consider = [&](int startMinute, int duration, int owner) {
                if (!(r.weekdays & (1 << owner))) return;
                int firstOffset = minuteNow + 1 - d * MinutesPerDay - startMinute;
                if (firstOffset < 0) firstOffset = 0;
                if (firstOffset >= duration) return;
                int first = (firstOffset + r.interval - 1) / r.interval * r.interval;
                for (int delta = first; delta < duration; delta += r.interval) {
                    time_t t = AtMinute(day, startMinute + delta);
                    if (t > after) {
                        if (!earliest || t < earliest) earliest = t;
                        break;
                    }
                }
            };
            // The overnight part of the grid is one run anchored on the day it opened.
            if (tail) consider(head * 30, (SlotsPerDay - head + tail) * 30, weekday);
            int slot = 0;
            while (slot < SlotsPerDay) {
                while (slot < SlotsPerDay && !SlotSelected(r, slot)) ++slot;
                int firstSlot = slot;
                while (slot < SlotsPerDay && SlotSelected(r, slot)) ++slot;
                if (firstSlot == slot) break;
                if (tail && (firstSlot == head || firstSlot < tail)) continue;
                consider(firstSlot * 30, (slot - firstSlot) * 30, weekday);
            }
        }
        if (earliest) return earliest;
    }
    return 0;
}

time_t NextReminder(const Rule* rules, int count, time_t after) {
    time_t next = 0;
    for (int i = 0; i < count; ++i) {
        time_t candidate = NextReminder(rules[i], after);
        if (candidate && (!next || candidate < next)) next = candidate;
    }
    return next;
}