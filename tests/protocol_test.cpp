#include "../src/protocol.h"
#include <cassert>
#include <cstdio>
using namespace wq;
int main() {
    // Captured from real headset
    const uint8_t eq[] = {0x03,0x33,0x02,0x00,0x09,0x07,0x00,0x0c,0x0c,0x0c,0x0c,0x0c,0x0c,0x0c,
                          0x01,0x41,0x02,0x00,0x02,0x63,0x64};
    Parser p; auto fr = p.feed(eq, 10);            // split delivery
    assert(fr.empty());
    auto fr2 = p.feed(eq + 10, sizeof eq - 10);
    assert(fr2.size() == 2);
    auto e = decodeEq(fr2[0]); assert(e && e->bands == 7 && e->bank == 0 && e->gains[3] == 0.0);
    auto b = decodeBattery(fr2[1]); assert(b && b->left == 99 && b->right == 100);
    assert(gainToParam(-6) == 0 && gainToParam(0) == 12 && gainToParam(6) == 24);
    Builder bl;
    auto g = bl.get(GetBattery); assert((g == std::vector<uint8_t>{0,65,1,1,1,0}));
    auto s = bl.set(SetNoise, 1); assert((s == std::vector<uint8_t>{1,54,1,1,1,1}));
    auto q = bl.setEq(1, {0,0,0,0,0,0,6}); assert(q.size() == 14 && q[4] == 9 && q[13] == 24);
    std::puts("protocol tests OK");
}
