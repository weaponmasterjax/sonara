#include "headsetclient.h"
#include <QBluetoothUuid>

static const QBluetoothUuid kSpp(QStringLiteral("00001101-0000-1000-8000-00805F9B34FB"));

HeadsetClient::HeadsetClient(QObject* parent) : QObject(parent) {
    connect(&sock_, &QBluetoothSocket::connected, this, [this] {
        emit connectedChanged(true);
        requestAll();
        pollTimer_.start(30000);
    });
    connect(&sock_, &QBluetoothSocket::disconnected, this, [this] {
        pollTimer_.stop(); txq_.clear();
        emit connectedChanged(false);
    });
    connect(&sock_, &QBluetoothSocket::errorOccurred, this, [this](QBluetoothSocket::SocketError) {
        emit errorText(sock_.errorString());
    });
    connect(&sock_, &QBluetoothSocket::readyRead, this, &HeadsetClient::onReadyRead);
    // The firmware needs ~100 ms between writes (the original app sleeps 100 ms per write).
    txTimer_.setInterval(100);
    connect(&txTimer_, &QTimer::timeout, this, &HeadsetClient::pump);
    connect(&pollTimer_, &QTimer::timeout, this, &HeadsetClient::getBattery);
}

bool HeadsetClient::isConnected() const { return sock_.state() == QBluetoothSocket::SocketState::ConnectedState; }

void HeadsetClient::connectTo(const QBluetoothAddress& addr) {
    if (sock_.state() != QBluetoothSocket::SocketState::UnconnectedState) sock_.abort();
    parser_ = wq::Parser{};
    sock_.connectToService(addr, kSpp);
}
void HeadsetClient::disconnectFromDevice() { sock_.disconnectFromService(); }

void HeadsetClient::send(const std::vector<uint8_t>& f) {
    if (!isConnected()) return;
    txq_.enqueue(QByteArray(reinterpret_cast<const char*>(f.data()), int(f.size())));
    if (!txTimer_.isActive()) { pump(); txTimer_.start(); }
}
void HeadsetClient::pump() {
    if (txq_.isEmpty()) { txTimer_.stop(); return; }
    const QByteArray b = txq_.dequeue();
    emit log(QStringLiteral("TX ") + QString::fromLatin1(b.toHex(' ')));
    sock_.write(b);
}

void HeadsetClient::onReadyRead() {
    const QByteArray d = sock_.readAll();
    emit log(QStringLiteral("RX ") + QString::fromLatin1(d.toHex(' ')));
    for (const auto& f : parser_.feed(reinterpret_cast<const uint8_t*>(d.constData()), size_t(d.size()))) handle(f);
}

void HeadsetClient::handle(const wq::Frame& f) {
    using namespace wq;
    const bool resp = f.type == Response, notif = f.type == Notify;
    if (!resp && !notif) return;
    const int v = f.data.empty() ? 0 : f.data[0];
    switch (f.cmd) {
    case GetSerial:   if (resp) emit serial(QString::fromStdString(decodeSerial(f)), QString::fromStdString(toHex(f.data))); break;
    case GetBattery:  if (auto b = decodeBattery(f)) emit battery(b->left, b->right); break;
    case GetNoise:    emit noise(v); break;
    case GetTouch:    emit touch(v == 1); break;
    case GetGaming:   emit gaming(v == 1); break;
    case GetMultipoint: emit multipoint(v == 1); break;
    case GetLang:     emit language(v); break;
    case GetGuidance: emit guidanceTone(v == 1); break;
    case GetEqParam:  if (auto e = decodeEq(f)) emit eq(e->bank, QList<double>(e->gains.begin(), e->gains.end())); break;
    // Setter acks: the original app re-reads the value after every ack.
    case SetNoise:      send(builder_.get(GetNoise)); break;
    case SetTouch:      send(builder_.get(GetTouch)); break;
    case SetGaming:     send(builder_.get(GetGaming)); break;
    case SetMultipoint: send(builder_.get(GetMultipoint)); break;
    case SetLang:       send(builder_.get(GetLang)); break;
    case SetGuidance:   send(builder_.get(GetGuidance)); break;
    case SetEqParam:
    case SetEqBank:     send(builder_.get(GetEqParam)); break;
    default: break;
    }
}

void HeadsetClient::requestAll() {
    using namespace wq;
    for (Cmd c : {GetSerial, GetBattery, GetNoise, GetEqParam, GetTouch, GetGaming, GetMultipoint, GetLang, GetGuidance})
        send(builder_.get(c));
}
void HeadsetClient::getBattery()        { send(builder_.get(wq::GetBattery)); }
void HeadsetClient::setNoise(int v)     { send(builder_.set(wq::SetNoise, uint8_t(v))); }
void HeadsetClient::setTouch(bool on)   { send(builder_.set(wq::SetTouch, on)); }
void HeadsetClient::setGaming(bool on)  { send(builder_.set(wq::SetGaming, on)); }
void HeadsetClient::setMultipoint(bool on) { send(builder_.set(wq::SetMultipoint, on)); }
void HeadsetClient::setLanguage(int v)  { send(builder_.set(wq::SetLang, uint8_t(v))); }
void HeadsetClient::setGuidanceTone(bool on) { send(builder_.set(wq::SetGuidance, on)); }
void HeadsetClient::setEqBank(int bank) { send(builder_.set(wq::SetEqBank, uint8_t(bank))); }
void HeadsetClient::setEq(int bank, const std::vector<double>& g) { send(builder_.setEq(uint8_t(bank), g)); }
