#pragma once
#include <ctime>

constexpr int MinutesPerDay = 1440;
constexpr int MaxTimes = 32;

struct Rule {
    bool fixed = false;
    int interval = 45;
    int start = 9 * 60;
    int end = 18 * 60;
    int weekdays = 0x7f; // Bit zero is Monday. An overnight window belongs to its starting day.
    int count = 3;
    int times[MaxTimes] = {600, 870, 990};
};

bool ParseClock(const wchar_t* text, int& minutes);
bool ParseTimes(const wchar_t* text, Rule& rule);
bool InWindow(const Rule& rule, int clockMinute);
bool IsActive(const Rule& rule, time_t when);
time_t NextReminder(const Rule& rule, time_t after);
time_t NextReminder(const Rule* rules, int count, time_t after);
