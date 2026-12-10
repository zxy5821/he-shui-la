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

static int WindowLength(const Rule& r) {
    return r.end > r.start ? r.end - r.start : MinutesPerDay + r.end - r.start;
}

static int Offset(const Rule& r, int minute) {
    return (minute - r.start + MinutesPerDay) % MinutesPerDay;
}

bool InWindow(const Rule& r, int minute) {
    return Offset(r, minute) < WindowLength(r);
}

bool IsActive(const Rule& r, time_t when) {
    tm local{};
    if (localtime_s(&local, &when)) return false;
    int minute = local.tm_hour * 60 + local.tm_min;
    int weekday = (local.tm_wday + 6) % 7;
    if (minute < r.start) weekday = (weekday + 6) % 7;
    return InWindow(r, minute) && (r.weekdays & (1 << weekday)) != 0;
}

static time_t AtMinute(tm day, int minute) {
    day.tm_mday += minute / MinutesPerDay;
    int hour = minute % MinutesPerDay / 60;
    day.tm_hour = hour;
    day.tm_min = minute % 60;
    day.tm_sec = 0;
    day.tm_isdst = -1;
    time_t value = mktime(&day);
    // mktime normalizes a nonexistent local time during the spring clock change.
    return (day.tm_hour == hour && day.tm_min == minute % 60) ? value : -1;
}

time_t NextReminder(const Rule& r, time_t after) {
    tm current{};
    if (!r.weekdays || r.interval < 1 || localtime_s(&current, &after)) return 0;
    int minuteNow = current.tm_hour * 60 + current.tm_min;
    // Yesterday may own a window that continues past midnight. The extra week
    // also covers a selected day's only fixed time falling in a skipped DST hour.
    for (int d = -1; d <= 14; ++d) {
        int weekday = (current.tm_wday + 6 + d + 7) % 7;
        if (!(r.weekdays & (1 << weekday))) continue;
        int firstOffset = minuteNow + 1 - d * MinutesPerDay - r.start;
        if (firstOffset < 0) firstOffset = 0;
        int duration = WindowLength(r);
        if (firstOffset >= duration) continue;
        tm day = current;
        day.tm_mday += d;
        if (r.fixed) {
            time_t earliest = 0;
            for (int i = 0; i < r.count; ++i) {
                int delta = Offset(r, r.times[i]);
                if (delta < firstOffset || delta >= duration) continue;
                time_t t = AtMinute(day, r.start + delta);
                if (t > after && (!earliest || t < earliest)) earliest = t;
            }
            if (earliest) return earliest;
        } else {
            int first = (firstOffset + r.interval - 1) / r.interval * r.interval;
            for (int delta = first; delta < duration; delta += r.interval) {
                time_t t = AtMinute(day, r.start + delta);
                if (t > after) return t;
            }
        }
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
