#pragma once
#include <QMainWindow>
#include <QButtonGroup>
#include <QComboBox>
#include <QCheckBox>
#include <QLabel>
#include <QPlainTextEdit>
#include <QProgressBar>
#include <QPushButton>
#include <QSlider>
#include <QTimer>
#include <array>
#include "headsetclient.h"

class MainWindow : public QMainWindow {
    Q_OBJECT
public:
    MainWindow();
private:
    void refreshDevices();
    void applyEq();
    void setUiEnabled(bool on);
    void setBattery(QProgressBar* bar, QLabel* lbl, int v);
    void syncPresetFromSliders();
    QWidget* card(const QString& title, QLayout* inner);

    HeadsetClient cli_;
    QComboBox* devices_; QPushButton *connectBtn_, *refreshBtn_;
    QLabel *status_, *serial_, *batLv_, *batRv_;
    QProgressBar *batL_, *batR_;
    QButtonGroup* noiseGrp_;
    QCheckBox *touch_, *gaming_, *multi_, *tone_;
    QComboBox *lang_, *preset_;
    std::array<QSlider*, wq::kEqBands> sl_{};
    std::array<QLabel*, wq::kEqBands> slv_{};
    QTimer eqDebounce_;
    bool updating_ = false;
    QPlainTextEdit* log_;
    QWidget* body_;
};
