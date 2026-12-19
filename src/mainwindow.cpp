#include "mainwindow.h"
#include <QFormLayout>
#include <QGridLayout>
#include <QHBoxLayout>
#include <QVBoxLayout>
#include <QProcess>
#include <QRegularExpression>
#include <QSettings>
#include <QStyle>
#include <QGroupBox>
#include <QScreen>
#include <QScrollArea>
#include <QIcon>

namespace {
struct Preset { const char* name; std::array<double, wq::kEqBands> g; };
const Preset kPresets[] = {
    {"平直",     {0, 0, 0, 0, 0, 0, 0}},
    {"低音增强", {5, 4, 2, 0, 0, 0, 0}},
    {"人声",     {-1, -1, 0, 2, 3, 1, 0}},
    {"高音增强", {0, 0, 0, 0, 2, 4, 5}},
    {"V 型",     {4, 2, 0, -2, 0, 3, 4}},
};
constexpr int kCustom = int(sizeof(kPresets) / sizeof(kPresets[0]));
} // namespace

QWidget* MainWindow::card(const QString& title, QLayout* inner) {
    auto* g = new QGroupBox(title);
    g->setLayout(inner);
    return g;
}

MainWindow::MainWindow() {
    setWindowTitle("Sonara");
    setWindowIcon(QIcon::fromTheme("audio-headphones"));
    resize(520, 720);
    auto* scrollRoot = new QWidget;
    auto* root = new QVBoxLayout(scrollRoot); root->setContentsMargins(18, 16, 18, 16); root->setSpacing(12);
    auto* scroll = new QScrollArea; scroll->setWidgetResizable(true); scroll->setFrameShape(QFrame::NoFrame);
    scroll->setWidget(scrollRoot); setCentralWidget(scroll);

    // header
    auto* title = new QLabel("<span style='font-size:22px;font-weight:700'>Sonara</span>"
                             "<span style='color:gray'>  ·  ZE3000 SV</span>");
    root->addWidget(title);
    auto* row = new QHBoxLayout;
    devices_ = new QComboBox; devices_->setMinimumWidth(240);
    refreshBtn_ = new QPushButton("刷新"); connectBtn_ = new QPushButton("连接"); 
    row->addWidget(devices_, 1); row->addWidget(refreshBtn_); row->addWidget(connectBtn_);
    root->addLayout(row);
    status_ = new QLabel("未连接");  root->addWidget(status_);

    body_ = new QWidget; auto* bl = new QVBoxLayout(body_); bl->setContentsMargins(0, 0, 0, 0); bl->setSpacing(12);
    root->addWidget(body_, 1);

    // battery
    {
        auto* g = new QGridLayout; g->setColumnStretch(1, 1);
        auto bar = [](QProgressBar*& b) { b = new QProgressBar; b->setRange(0, 100); b->setTextVisible(false); b->setFixedHeight(10); };
        bar(batL_); bar(batR_);
        batLv_ = new QLabel("-"); batRv_ = new QLabel("-"); serial_ = new QLabel("-");
        serial_->setTextInteractionFlags(Qt::TextSelectableByMouse);
        g->addWidget(new QLabel("左耳"), 0, 0); g->addWidget(batL_, 0, 1); g->addWidget(batLv_, 0, 2);
        g->addWidget(new QLabel("右耳"), 1, 0); g->addWidget(batR_, 1, 1); g->addWidget(batRv_, 1, 2);
        g->addWidget(new QLabel("序列号"), 2, 0); g->addWidget(serial_, 2, 1, 1, 2);
        bl->addWidget(card("电量与设备", g));
    }

    // noise control: segmented buttons (verified: 1 ANC, 2 ambient, 3 wind-noise reduction)
    {
        auto* h = new QHBoxLayout; h->setSpacing(8);
        noiseGrp_ = new QButtonGroup(this); noiseGrp_->setExclusive(true);
        const struct { const char* n; int id; } items[] = {{"关闭", 0}, {"主动降噪", 1}, {"环境音", 2}, {"去风噪", 3}};
        for (auto& it : items) {
            auto* b = new QPushButton(it.n); b->setCheckable(true);
            noiseGrp_->addButton(b, it.id); h->addWidget(b, 1);
        }
        bl->addWidget(card("降噪模式", h));
    }

    // switches
    {
        auto* v = new QVBoxLayout;
        auto* gridSw = new QGridLayout;
        touch_ = new QCheckBox("触控操作"); gaming_ = new QCheckBox("游戏模式（低延迟）");
        multi_ = new QCheckBox("多点连接"); tone_ = new QCheckBox("提示音");
        lang_ = new QComboBox; lang_->addItem("English", 0); lang_->addItem("日本語", 1);
        gridSw->addWidget(touch_, 0, 0); gridSw->addWidget(gaming_, 0, 1); gridSw->addWidget(multi_, 1, 0); gridSw->addWidget(tone_, 1, 1);
        v->addLayout(gridSw);
        auto* lr = new QHBoxLayout; lr->addWidget(new QLabel("语音提示语言")); lr->addStretch(); lr->addWidget(lang_);
        v->addLayout(lr);
        bl->addWidget(card("功能", v));
    }

    // EQ
    {
        auto* v = new QVBoxLayout;
        preset_ = new QComboBox;
        for (auto& p : kPresets) preset_->addItem(p.name);
        preset_->addItem("自定义");
        v->addWidget(preset_);
        auto* sr = new QHBoxLayout;
        for (int i = 0; i < wq::kEqBands; ++i) {
            auto* col = new QVBoxLayout; col->setSpacing(4);
            sl_[i] = new QSlider(Qt::Vertical); sl_[i]->setRange(-12, 12); sl_[i]->setValue(0); sl_[i]->setMinimumHeight(100);
            slv_[i] = new QLabel("0"); slv_[i]->setAlignment(Qt::AlignCenter);
            auto* nm = new QLabel(QString("B%1").arg(i + 1)); nm->setAlignment(Qt::AlignCenter);
            
            col->addWidget(slv_[i]); col->addWidget(sl_[i], 1, Qt::AlignHCenter); col->addWidget(nm);
            sr->addLayout(col);
            connect(sl_[i], &QSlider::valueChanged, this, [this, i](int val) {
                slv_[i]->setText(QString::number(val / 2.0, 'g', 2));
                if (!updating_) { syncPresetFromSliders(); eqDebounce_.start(); }
            });
        }
        v->addLayout(sr);
        bl->addWidget(card("均衡器  ±6 dB", v));
    }

    log_ = new QPlainTextEdit; log_->setReadOnly(true); log_->setMaximumBlockCount(300); log_->setFixedHeight(70);
    log_->setVisible(qEnvironmentVariableIsSet("SONARA_DEBUG"));
    root->addWidget(log_);

    eqDebounce_.setSingleShot(true); eqDebounce_.setInterval(250);
    connect(&eqDebounce_, &QTimer::timeout, this, &MainWindow::applyEq);

    connect(preset_, &QComboBox::activated, this, [this](int i) {
        if (i >= kCustom) return;
        updating_ = true;
        for (int k = 0; k < wq::kEqBands; ++k) sl_[k]->setValue(int(kPresets[i].g[k] * 2));
        updating_ = false;
        applyEq();
    });
    connect(refreshBtn_, &QPushButton::clicked, this, &MainWindow::refreshDevices);
    connect(connectBtn_, &QPushButton::clicked, this, [this] {
        if (cli_.isConnected()) { cli_.disconnectFromDevice(); return; }
        const QString mac = devices_->currentData().toString();
        if (mac.isEmpty()) return;
        QSettings().setValue("mac", mac);
        status_->setText("连接中…"); cli_.connectTo(QBluetoothAddress(mac));
    });
    connect(noiseGrp_, &QButtonGroup::idClicked, &cli_, &HeadsetClient::setNoise);
    connect(touch_, &QCheckBox::clicked, &cli_, &HeadsetClient::setTouch);
    connect(gaming_, &QCheckBox::clicked, &cli_, &HeadsetClient::setGaming);
    connect(multi_, &QCheckBox::clicked, &cli_, &HeadsetClient::setMultipoint);
    connect(tone_, &QCheckBox::clicked, &cli_, &HeadsetClient::setGuidanceTone);
    connect(lang_, &QComboBox::activated, this, [this](int) { cli_.setLanguage(lang_->currentData().toInt()); });

    connect(&cli_, &HeadsetClient::connectedChanged, this, [this](bool c) {
        status_->setText(c ? "● 已连接" : "未连接");
        status_->setStyleSheet(c ? "color: #2e9e5b" : "");
        connectBtn_->setText(c ? "断开" : "连接"); setUiEnabled(c);
    });
    connect(&cli_, &HeadsetClient::errorText, this, [this](const QString& m) { status_->setText("错误: " + m); });
    connect(&cli_, &HeadsetClient::log, log_, &QPlainTextEdit::appendPlainText);
    connect(&cli_, &HeadsetClient::serial, this, [this](const QString& s, const QString& raw) { serial_->setText(s); serial_->setToolTip(raw); });
    connect(&cli_, &HeadsetClient::battery, this, [this](int l, int r) { setBattery(batL_, batLv_, l); setBattery(batR_, batRv_, r); });
    connect(&cli_, &HeadsetClient::noise, this, [this](int v) { if (auto* b = noiseGrp_->button(v)) b->setChecked(true); });
    connect(&cli_, &HeadsetClient::touch, touch_, &QCheckBox::setChecked);
    connect(&cli_, &HeadsetClient::gaming, gaming_, &QCheckBox::setChecked);
    connect(&cli_, &HeadsetClient::multipoint, multi_, &QCheckBox::setChecked);
    connect(&cli_, &HeadsetClient::guidanceTone, tone_, &QCheckBox::setChecked);
    connect(&cli_, &HeadsetClient::language, this, [this](int v) { int i = lang_->findData(v); if (i >= 0) lang_->setCurrentIndex(i); });
    connect(&cli_, &HeadsetClient::eq, this, [this](int, QList<double> g) {
        updating_ = true;
        for (int k = 0; k < wq::kEqBands && k < g.size(); ++k) sl_[k]->setValue(int(g[k] * 2));
        updating_ = false;
        syncPresetFromSliders();
    });

    setUiEnabled(false);
    refreshDevices();
    const int maxH = screen() ? screen()->availableGeometry().height() - 80 : 900;
    resize(520, qMin(scrollRoot->sizeHint().height() + 4, maxH));
    // auto-connect when the headset is already connected at the Bluetooth level
    QTimer::singleShot(300, this, [this] {
        const QString mac = devices_->currentData().toString();
        if (mac.isEmpty()) return;
        QProcess p; p.start("bluetoothctl", {"info", mac}); p.waitForFinished(2000);
        if (QString::fromUtf8(p.readAllStandardOutput()).contains("Connected: yes")) connectBtn_->click();
    });
}

void MainWindow::setUiEnabled(bool on) { body_->setEnabled(on); }

void MainWindow::setBattery(QProgressBar* bar, QLabel* lbl, int v) {
    bar->setEnabled(v >= 0); bar->setValue(qMax(v, 0));
    
    lbl->setText(v >= 0 ? QString("%1%").arg(v) : "—");
}

void MainWindow::syncPresetFromSliders() {
    int match = kCustom;
    for (int p = 0; p < kCustom && match == kCustom; ++p) {
        bool same = true;
        for (int k = 0; k < wq::kEqBands; ++k) if (sl_[k]->value() != int(kPresets[p].g[k] * 2)) same = false;
        if (same) match = p;
    }
    preset_->setCurrentIndex(match);
}

void MainWindow::applyEq() {
    std::vector<double> g; bool flat = true;
    for (auto* s : sl_) { g.push_back(s->value() / 2.0); if (s->value()) flat = false; }
    cli_.setEq(flat ? 0 : 1, g);
}

// Paired devices come from BlueZ, no discovery scan needed.
void MainWindow::refreshDevices() {
    devices_->clear();
    QProcess p; p.start("bluetoothctl", {"devices"}); p.waitForFinished(3000);
    static const QRegularExpression re(R"(Device\s+([0-9A-Fa-f:]{17})\s+(.*))");
    int pick = -1;
    for (const QString& line : QString::fromUtf8(p.readAllStandardOutput()).split('\n')) {
        auto m = re.match(line.trimmed()); if (!m.hasMatch()) continue;
        devices_->addItem(QString("%1  (%2)").arg(m.captured(2), m.captured(1)), m.captured(1));
        if (m.captured(2).contains("ZE3000", Qt::CaseInsensitive)) pick = devices_->count() - 1;
    }
    int li = devices_->findData(QSettings().value("mac").toString());
    devices_->setCurrentIndex(pick >= 0 ? pick : (li >= 0 ? li : 0));
}
