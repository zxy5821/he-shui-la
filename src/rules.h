#pragma once
#include <ctime>
#include <cstdint>

constexpr int MinutesPerDay = 1440;
constexpr int MaxTimes = 32;
constexpr int SlotsPerDay = 48;

struct Rule {
    bool fixed = false;
    int interval = 45;
    uint64_t slots = ((uint64_t(1) << 36) - 1) ^ ((uint64_t(1) << 18) - 1); // 09:00-18:00
    int weekdays = 0x7f; // Bit zero is Monday.
    int count = 3;
    int times[MaxTimes] = {600, 870, 990};
};

inline bool SlotSelected(const Rule& rule, int slot) {
    return slot >= 0 && slot < SlotsPerDay && (rule.slots & (uint64_t(1) << slot)) != 0;
}

inline void SetSlot(Rule& rule, int slot, bool selected) {
    if (slot < 0 || slot >= SlotsPerDay) return;
    if (selected) rule.slots |= uint64_t(1) << slot;
    else rule.slots &= ~(uint64_t(1) << slot);
}

uint64_t MaskForRange(int startMinute, int endMinute);
bool ParseClock(const wchar_t* text, int& minutes);
bool ParseTimes(const wchar_t* text, Rule& rule);
bool InWindow(const Rule& rule, int clockMinute);
bool IsActive(const Rule& rule, time_t when);
time_t NextReminder(const Rule& rule, time_t after);
time_t NextReminder(const Rule* rules, int count, time_t after);