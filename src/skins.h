#pragma once
#include "resource.h"

inline constexpr const wchar_t* SkinNames[] = {
    L"焦糖水獭",
    L"蜜桃小猫",
    L"薄荷青蛙",
    L"柠檬汽水 · 动态 GIF",
    L"草莓奶昔 · 动态 GIF",
    L"抹茶团子 · 动态 GIF",
    L"奶牛猫 · 动态 GIF",
    L"橘猫 · 动态 GIF",
    L"布偶猫 · 动态 GIF",
};
inline constexpr int SkinPetIds[] = {
    ID_PET_OTTER, ID_PET_CAT, ID_PET_FROG,
    ID_PET_LEMON, ID_PET_STRAWBERRY, ID_PET_MATCHA,
    ID_PET_COWCAT, ID_PET_ORANGECAT, ID_PET_RAGDOLL,
};
inline constexpr int SkinCloudIds[] = {
    ID_CLOUD_OTTER, ID_CLOUD_CAT, ID_CLOUD_FROG,
    ID_CLOUD_LEMON, ID_CLOUD_STRAWBERRY, ID_CLOUD_MATCHA,
    ID_CLOUD_COWCAT, ID_CLOUD_ORANGECAT, ID_CLOUD_RAGDOLL,
};
inline constexpr int SkinCount = sizeof(SkinNames) / sizeof(SkinNames[0]);