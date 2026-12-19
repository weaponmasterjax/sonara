// WuQi "custom command" protocol used by final ZE3000 SV (final CONNECT app).
// Transport: RFCOMM (SPP UUID 00001101-..., SDP name "COM5"), raw bytes, no outer framing.
// Frame:  [seq(0..15), cmd, type, frameSeq(=1), len, data[len]]
//   type: 1 = request, 2 = response, 3 = notify (battery 0x41, noise 0x35)
#pragma once
#include <cstdint>
#include <string>
#include <vector>
#include <optional>

namespace wq {

enum Cmd : uint8_t {
    GetSerial = 50, GetEqParam = 51, SetEqParam = 52,
    GetNoise = 53, SetNoise = 54,
    GetGaming = 55, SetGaming = 56,
    GetMultipoint = 57, SetMultipoint = 58,
    GetLang = 59, SetLang = 60,
    GetGuidance = 61, SetGuidance = 62,
    GetTouch = 63, SetTouch = 64,
    GetBattery = 65, GetEqBank = 66, SetEqBank = 67,
};
enum Type : uint8_t { Request = 1, Response = 2, Notify = 3 };

struct Frame {
    uint8_t seq = 0, cmd = 0, type = 0, frame = 0;
    std::vector<uint8_t> data;
};

constexpr int kEqBands = 7;
constexpr double kEqMin = -6.0, kEqMax = 6.0, kEqStep = 0.5;
inline const double kEqFreqHz[kEqBands] = {0,0,0,0,0,0,0}; // band centre freqs are fixed in firmware (unknown)

// Gain <-> wire value: param = (gain + 6) / 0.5, 12 == 0 dB
uint8_t gainToParam(double gainDb);
double paramToGain(int param);

class Builder {
public:
    std::vector<uint8_t> get(Cmd c);                       // read request
    std::vector<uint8_t> set(Cmd c, uint8_t value);        // 1-byte setter
    std::vector<uint8_t> setEq(uint8_t bank, const std::vector<double>& gains7); // 7 gains in dB
private:
    uint8_t seq_ = 0;
    std::vector<uint8_t> make(Cmd c, const std::vector<uint8_t>& data);
};

// Stream reassembler: feed raw bytes, get complete frames.
class Parser {
public:
    std::vector<Frame> feed(const uint8_t* p, size_t n);
private:
    std::vector<uint8_t> buf_;
};

struct Battery { int left = -1, right = -1; }; // -1 = absent / not valid (>100)
std::optional<Battery> decodeBattery(const Frame& f);
std::string decodeSerial(const Frame& f);              // app shows low nibble of each byte
std::string toHex(const std::vector<uint8_t>& v);
struct EqState { int bands = 0; int bank = 0; std::vector<double> gains; };
std::optional<EqState> decodeEq(const Frame& f);

} // namespace wq
