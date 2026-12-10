#include "../src/bubble_animation.h"
#include <cassert>
#include <cstdio>

int main() {
    using bubble_animation::At;
    for (int effect = 0; effect < 3; ++effect) {
        constexpr ULONGLONG fade = 800;
        assert(At(0, effect, (int)fade).alpha == 0);
        assert(At(fade / 2, effect, (int)fade).alpha > 0);
        assert(At(fade + 10, effect, (int)fade).alpha == 255);

        ULONGLONG visible = effect == 1 ? 520 : effect == 2 ? 2600 : 1500;
        ULONGLONG actualFade = effect == 1 ? 420 : fade;
        ULONGLONG hiddenStart = actualFade + visible + actualFade;
        auto invisible = At(hiddenStart + 10, effect, (int)fade);
        assert(invisible.alpha == 0 && !invisible.visible);

        ULONGLONG hidden = effect == 1 ? 160 : effect == 2 ? 420 : 260;
        ULONGLONG cycle = hiddenStart + hidden;
        assert(At(cycle - 1, effect, (int)fade).alpha == 0);
        assert(At(cycle + actualFade / 2, effect, (int)fade).alpha > 0);
    }
    auto steady = At(12345, 3, 800);
    assert(steady.alpha == 255 && steady.visible);
    puts("Bubble animation reaches full transparency and reappears.");
}
