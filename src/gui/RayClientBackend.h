#pragma once
#include <QObject>
#include <QString>
#include <QThread>
#include <memory>
#include <caf/all.hpp>
#include <caf/io/all.hpp>
#include "../ray_caf_common.h"

// Qt-based backend that bridges CAF ray_client logic to QML
class RayClientBackend : public QObject {
    Q_OBJECT
    Q_PROPERTY(QString host READ host WRITE setHost NOTIFY hostChanged)
    Q_PROPERTY(int port READ port WRITE setPort NOTIFY portChanged)
    Q_PROPERTY(QString deviceId READ deviceId WRITE setDeviceId NOTIFY deviceIdChanged)
    Q_PROPERTY(bool connected READ connected NOTIFY connectedChanged)
    Q_PROPERTY(double currentVoltage READ currentVoltage NOTIFY currentVoltageChanged)
    Q_PROPERTY(double currentCurrent READ currentCurrent NOTIFY currentCurrentChanged)
    Q_PROPERTY(double temperature READ temperature NOTIFY temperatureChanged)
    Q_PROPERTY(bool xrayOn READ xrayOn NOTIFY xrayOnChanged)
    Q_PROPERTY(int faultCode READ faultCode NOTIFY faultCodeChanged)
    Q_PROPERTY(QString statusMessage READ statusMessage NOTIFY statusMessageChanged)
    Q_PROPERTY(QStringList deviceList READ deviceList NOTIFY deviceListChanged)

public:
    explicit RayClientBackend(QObject* parent = nullptr);
    ~RayClientBackend() override;

    QString host() const { return m_host; }
    void setHost(const QString& h) { if (m_host != h) { m_host = h; emit hostChanged(); } }

    int port() const { return m_port; }
    void setPort(int p) { if (m_port != p) { m_port = p; emit portChanged(); } }

    QString deviceId() const { return m_deviceId; }
    void setDeviceId(const QString& d) { if (m_deviceId != d) { m_deviceId = d; emit deviceIdChanged(); } }

    bool connected() const { return m_connected; }
    double currentVoltage() const { return m_currentVoltage; }
    double currentCurrent() const { return m_currentCurrent; }
    double temperature() const { return m_temperature; }
    bool xrayOn() const { return m_xrayOn; }
    int faultCode() const { return m_faultCode; }
    QString statusMessage() const { return m_statusMessage; }
    QStringList deviceList() const { return m_deviceList; }

public slots:
    void connectToServer();
    void disconnectFromServer();
    void queryDeviceList();
    void setVoltage(double kv);
    void setCurrent(double ma);
    void setEnable(bool on);
    void clearFault();
    void queryStatus();

signals:
    void hostChanged();
    void portChanged();
    void deviceIdChanged();
    void deviceListChanged();
    void connectedChanged();
    void currentVoltageChanged();
    void currentCurrentChanged();
    void temperatureChanged();
    void xrayOnChanged();
    void faultCodeChanged();
    void statusMessageChanged();
    void errorOccurred(const QString& message);

private:
    void updateStatus(const StatusInfo& info);
    void setConnected(bool c);
    void setStatusMessage(const QString& msg);

    QString m_host = "127.0.0.1";
    int m_port = 5555;
    QString m_deviceId = "dev0";
    bool m_connected = false;
    double m_currentVoltage = 0.0;
    double m_currentCurrent = 0.0;
    double m_temperature = 0.0;
    bool m_xrayOn = false;
    int m_faultCode = 0;
    QString m_statusMessage;
    QStringList m_deviceList;

    // CAF system and actors
    std::unique_ptr<caf::actor_system_config> m_cfg;
    std::unique_ptr<caf::actor_system> m_system;
    caf::actor m_server;
    caf::actor m_clientActor;
    std::unique_ptr<caf::scoped_actor> m_self;
};
