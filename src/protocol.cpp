#include "protocol.h"
#include <cmath>
#include <cstdio>
#include <algorithm>

namespace wq {

uint8_t gainToParam(double g) {
    g = std::clamp(g, kEqMin, kEqMax);
    return static_cast<uint8_t>(std::lround((g - kEqMin) / kEqStep));
}
double paramToGain(int p) {
    if (p < 0 || p > 24) return 0.0;      // app: default -> 0 dB
    return kEqMin + p * kEqStep;
}

std::vector<uint8_t> Builder::make(Cmd c, const std::vector<uint8_t>& d) {
    std::vector<uint8_t> out{seq_, static_cast<uint8_t>(c), Request, 1, static_cast<uint8_t>(d.size())};
    out.insert(out.end(), d.begin(), d.end());
    seq_ = (seq_ + 1) & 0x0F;
    return out;
}
std::vector<uint8_t> Builder::get(Cmd c) { return make(c, {0}); }
std::vector<uint8_t> Builder::set(Cmd c, uint8_t v) { return make(c, {v}); }
std::vector<uint8_t> Builder::setEq(uint8_t bank, const std::vector<double>& g) {
    std::vector<uint8_t> d{static_cast<uint8_t>(kEqBands), bank};
    for (int i = 0; i < kEqBands; ++i) d.push_back(gainToParam(i < (int)g.size() ? g[i] : 0.0));
    return make(SetEqParam, d);
}

std::vector<Frame> Parser::feed(const uint8_t* p, size_t n) {
    buf_.insert(buf_.end(), p, p + n);
    std::vector<Frame> out;
    size_t pos = 0;
    while (buf_.size() - pos >= 5) {
        size_t len = buf_[pos + 4];
        if (buf_.size() - pos < 5 + len) break;
        Frame f{buf_[pos], buf_[pos + 1], buf_[pos + 2], buf_[pos + 3],
                std::vector<uint8_t>(buf_.begin() + pos + 5, buf_.begin() + pos + 5 + len)};
        out.push_back(std::move(f));
        pos += 5 + len;
    }
    buf_.erase(buf_.begin(), buf_.begin() + pos);
    if (buf_.size() > 4096) buf_.clear(); // desync guard
    return out;
}

std::optional<Battery> decodeBattery(const Frame& f) {
    if (f.data.size() < 2) return std::nullopt;
    Battery b;
    b.left  = f.data[0] <= 100 ? f.data[0] : -1;
    b.right = f.data[1] <= 100 ? f.data[1] : -1;
    return b;
}
std::string decodeSerial(const Frame& f) {
    std::string s; char t[4];
    for (uint8_t b : f.data) { std::snprintf(t, sizeof t, "%02X", b); s += t[1]; }
    return s;
}
std::string toHex(const std::vector<uint8_t>& v) {
    std::string s; char t[4];
    for (size_t i = 0; i < v.size(); ++i) { std::snprintf(t, sizeof t, "%02x", v[i]); if (i) s += ' '; s += t; }
    return s;
}
std::optional<EqState> decodeEq(const Frame& f) {
    if (f.data.size() < 2) return std::nullopt;
    EqState e; e.bands = f.data[0]; e.bank = f.data[1];
    if (e.bands < 1 || f.data.size() < 2u + e.bands) return std::nullopt;
    for (int i = 0; i < e.bands; ++i) e.gains.push_back(paramToGain(f.data[2 + i]));
    return e;
}

} // namespace wq
