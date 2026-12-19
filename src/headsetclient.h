#pragma once
#include <QObject>
#include <QBluetoothAddress>
#include <QBluetoothSocket>
#include <QTimer>
#include <QQueue>
#include "protocol.h"

// Talks the WuQi custom-command protocol over RFCOMM (SPP).
class HeadsetClient : public QObject {
    Q_OBJECT
public:
    explicit HeadsetClient(QObject* parent = nullptr);
    bool isConnected() const;
    void connectTo(const QBluetoothAddress& addr);
    void disconnectFromDevice();

    void requestAll();                       // read every setting
    void getBattery();
    void setNoise(int v);                    // 0 = off, N = mode N
    void setTouch(bool on);
    void setGaming(bool on);
    void setMultipoint(bool on);
    void setLanguage(int v);                 // 0 = English, 1 = Japanese
    void setGuidanceTone(bool on);
    void setEqBank(int bank);
    void setEq(int bank, const std::vector<double>& gains);

signals:
    void connectedChanged(bool connected);
    void errorText(const QString& msg);
    void log(const QString& line);
    void serial(const QString& s, const QString& rawHex);
    void battery(int left, int right);       // -1 = unavailable
    void noise(int value);
    void touch(bool on);
    void gaming(bool on);
    void multipoint(bool on);
    void language(int v);
    void guidanceTone(bool on);
    void eq(int bank, QList<double> gains);

private:
    void send(const std::vector<uint8_t>& frame);
    void pump();
    void onReadyRead();
    void handle(const wq::Frame& f);

    QBluetoothSocket sock_{QBluetoothServiceInfo::RfcommProtocol};
    wq::Builder builder_;
    wq::Parser parser_;
    QQueue<QByteArray> txq_;
    QTimer txTimer_;
    QTimer pollTimer_;
};
