#include "RayClientBackend.h"
#include <caf/init_global_meta_objects.hpp>
#include <QDebug>
#include <thread>
#include <spdlog/spdlog.h>
#include <spdlog/sinks/stdout_color_sinks.h>

RayClientBackend::RayClientBackend(QObject* parent)
    : QObject(parent)
{
    // Initialize spdlog
    try {
        auto console_sink = std::make_shared<spdlog::sinks::stdout_color_sink_mt>();
        auto logger = std::make_shared<spdlog::logger>("gui", console_sink);
        logger->set_level(spdlog::level::debug);
        spdlog::register_logger(logger);
        spdlog::set_default_logger(logger);
    } catch (...) {}
    
    caf::init_global_meta_objects<caf::id_block::ray_types>();
    caf::core::init_global_meta_objects();
    caf::io::middleman::init_global_meta_objects();
}

RayClientBackend::~RayClientBackend()
{
    disconnectFromServer();
}

void RayClientBackend::connectToServer()
{
    if (m_connected) {
        setStatusMessage("Already connected");
        return;
    }

    spdlog::info("Connecting to server at {}:{}", m_host.toStdString(), m_port);

    try {
        m_cfg = std::make_unique<caf::actor_system_config>();
        m_cfg->load<caf::io::middleman>();
        m_system = std::make_unique<caf::actor_system>(*m_cfg);

        auto maybe_remote = caf::io::remote_actor(*m_system, m_host.toStdString(), static_cast<uint16_t>(m_port));
        if (!maybe_remote) {
            QString errMsg = QString("Connection failed: %1").arg(QString::fromStdString(caf::to_string(maybe_remote.error())));
            spdlog::error("Connection error: {}", errMsg.toStdString());
            setStatusMessage(errMsg);
            emit errorOccurred(errMsg);
            return;
        }
        m_server = caf::actor_cast<caf::actor>(*maybe_remote);
        if (!m_server) {
            QString errMsg = "Failed to cast remote actor";
            spdlog::error(errMsg.toStdString());
            setStatusMessage(errMsg);
            emit errorOccurred(errMsg);
            return;
        }
        spdlog::info("Remote actor obtained");

        // Spawn client actor to receive status updates
        m_clientActor = m_system->spawn([this](caf::event_based_actor* self) -> caf::behavior {
            return {
                [this](const StatusUpdate& su) {
                    updateStatus(su.info);
                },
                [this](const ErrorReport& er) {
                    QString errMsg = QString("Error from device: %1").arg(QString::fromStdString(er.ev.message));
                    setStatusMessage(errMsg);
                    emit errorOccurred(errMsg);
                }
            };
        });
        
        if (!m_clientActor) {
            QString errMsg = "Failed to spawn client actor";
            spdlog::error(errMsg.toStdString());
            setStatusMessage(errMsg);
            emit errorOccurred(errMsg);
            return;
        }
        spdlog::info("Client actor spawned");

        m_self = std::make_unique<caf::scoped_actor>(*m_system);

        // Subscribe to device updates, pass our client actor
        Subscribe sub{m_deviceId.toStdString(), m_clientActor};
        bool subscribed = false;
        spdlog::info("Sending Subscribe request for device: {}", m_deviceId.toStdString());
        (*m_self)->request(m_server, std::chrono::seconds(3), sub).receive(
            [&](bool ok) { 
                subscribed = ok;
                spdlog::info("Subscribe response: {}", ok);
            },
            [&](caf::error& err) {
                QString errMsg = QString("Subscribe error: %1").arg(QString::fromStdString(caf::to_string(err)));
                spdlog::error("Subscribe error: {}", errMsg.toStdString());
                setStatusMessage(errMsg);
                emit errorOccurred(errMsg);
            }
        );

        if (subscribed) {
            setConnected(true);
            setStatusMessage("Connected to server");
            spdlog::info("Connected successfully to device: {}", m_deviceId.toStdString());
            queryStatus(); // Initial status query
        } else {
            setStatusMessage("Subscription failed");
            spdlog::warn("Subscription failed");
            emit errorOccurred("Subscription failed");
        }
    } catch (const std::exception& e) {
        QString errMsg = QString("Exception: %1").arg(e.what());
        spdlog::error("Connection exception: {}", e.what());
        setStatusMessage(errMsg);
        emit errorOccurred(errMsg);
    }
}

void RayClientBackend::disconnectFromServer()
{
    if (!m_connected) return;

    try {
        if (m_self && m_server) {
            Unsubscribe unsub{m_deviceId.toStdString(), m_clientActor};
            (*m_self)->request(m_server, std::chrono::seconds(3), unsub).receive(
                [](bool) {},
                [](caf::error&) {}
            );
        }
    } catch (...) {}

    m_self.reset();
    m_clientActor = caf::actor{};
    m_server = caf::actor{};
    m_system.reset();
    m_cfg.reset();

    setConnected(false);
    setStatusMessage("Disconnected");
}

void RayClientBackend::queryDeviceList()
{
    if (!m_connected || !m_self) {
        emit errorOccurred("Not connected");
        return;
    }

    std::thread([this]() {
        try {
            (*m_self)->request(m_server, std::chrono::seconds(5), QueryDeviceList{}).receive(
                [this](const DeviceListResult& result) {
                    QStringList qDevices;
                    for (const auto& dev : result.devices) {
                        qDevices.append(QString::fromStdString(dev));
                    }
                    if (m_deviceList != qDevices) {
                        m_deviceList = qDevices;
                        emit deviceListChanged();
                    }
                    QString msg = QString("Device list updated: %1 devices").arg(result.devices.size());
                    setStatusMessage(msg);
                },
                [this](caf::error& err) {
                    QString errMsg = QString("QueryDeviceList error: %1").arg(QString::fromStdString(caf::to_string(err)));
                    setStatusMessage(errMsg);
                    emit errorOccurred(errMsg);
                }
            );
        } catch (const std::exception& e) {
            emit errorOccurred(QString("Exception: %1").arg(e.what()));
        }
    }).detach();
}

void RayClientBackend::setVoltage(double kv)
{
    if (!m_connected || !m_self) {
        emit errorOccurred("Not connected");
        return;
    }

    SetVoltage cmd{kv, m_deviceId.toStdString()};
    std::thread([this, cmd]() {
        try {
            (*m_self)->request(m_server, std::chrono::seconds(5), cmd).receive(
                [this](bool result) {
                    QString msg = result ? "Voltage set successfully" : "Failed to set voltage";
                    setStatusMessage(msg);
                    if (!result) emit errorOccurred(msg);
                },
                [this](caf::error& err) {
                    QString errMsg = QString("SetVoltage error: %1").arg(QString::fromStdString(caf::to_string(err)));
                    setStatusMessage(errMsg);
                    emit errorOccurred(errMsg);
                }
            );
        } catch (const std::exception& e) {
            emit errorOccurred(QString("Exception: %1").arg(e.what()));
        }
    }).detach();
}

void RayClientBackend::setCurrent(double ma)
{
    if (!m_connected || !m_self) {
        emit errorOccurred("Not connected");
        return;
    }

    SetCurrent cmd{ma, m_deviceId.toStdString()};
    std::thread([this, cmd]() {
        try {
            (*m_self)->request(m_server, std::chrono::seconds(5), cmd).receive(
                [this](bool result) {
                    QString msg = result ? "Current set successfully" : "Failed to set current";
                    setStatusMessage(msg);
                    if (!result) emit errorOccurred(msg);
                },
                [this](caf::error& err) {
                    QString errMsg = QString("SetCurrent error: %1").arg(QString::fromStdString(caf::to_string(err)));
                    setStatusMessage(errMsg);
                    emit errorOccurred(errMsg);
                }
            );
        } catch (const std::exception& e) {
            emit errorOccurred(QString("Exception: %1").arg(e.what()));
        }
    }).detach();
}

void RayClientBackend::setEnable(bool on)
{
    if (!m_connected || !m_self) {
        emit errorOccurred("Not connected");
        return;
    }

    SetEnable cmd{on, m_deviceId.toStdString()};
    std::thread([this, cmd, on]() {
        try {
            (*m_self)->request(m_server, std::chrono::seconds(5), cmd).receive(
                [this, on](bool result) {
                    QString msg = result ? 
                        (on ? "X-ray enabled" : "X-ray disabled") : 
                        "Failed to change X-ray state";
                    setStatusMessage(msg);
                    if (!result) emit errorOccurred(msg);
                },
                [this](caf::error& err) {
                    QString errMsg = QString("SetEnable error: %1").arg(QString::fromStdString(caf::to_string(err)));
                    setStatusMessage(errMsg);
                    emit errorOccurred(errMsg);
                }
            );
        } catch (const std::exception& e) {
            emit errorOccurred(QString("Exception: %1").arg(e.what()));
        }
    }).detach();
}

void RayClientBackend::clearFault()
{
    if (!m_connected || !m_self) {
        emit errorOccurred("Not connected");
        return;
    }

    ClearFault cmd{m_deviceId.toStdString()};
    std::thread([this, cmd]() {
        try {
            (*m_self)->request(m_server, std::chrono::seconds(5), cmd).receive(
                [this](bool result) {
                    QString msg = result ? "Fault cleared" : "Failed to clear fault";
                    setStatusMessage(msg);
                    if (!result) emit errorOccurred(msg);
                },
                [this](caf::error& err) {
                    QString errMsg = QString("ClearFault error: %1").arg(QString::fromStdString(caf::to_string(err)));
                    setStatusMessage(errMsg);
                    emit errorOccurred(errMsg);
                }
            );
        } catch (const std::exception& e) {
            emit errorOccurred(QString("Exception: %1").arg(e.what()));
        }
    }).detach();
}

void RayClientBackend::queryStatus()
{
    if (!m_connected || !m_self) {
        emit errorOccurred("Not connected");
        return;
    }

    QueryStatus cmd{m_deviceId.toStdString()};
    std::thread([this, cmd]() {
        try {
            (*m_self)->request(m_server, std::chrono::seconds(5), cmd).receive(
                [this](const StatusInfo& info) {
                    updateStatus(info);
                    setStatusMessage("Status updated");
                },
                [this](caf::error& err) {
                    QString errMsg = QString("QueryStatus error: %1").arg(QString::fromStdString(caf::to_string(err)));
                    setStatusMessage(errMsg);
                    emit errorOccurred(errMsg);
                }
            );
        } catch (const std::exception& e) {
            emit errorOccurred(QString("Exception: %1").arg(e.what()));
        }
    }).detach();
}

void RayClientBackend::updateStatus(const StatusInfo& info)
{
    if (m_currentVoltage != info.kV) {
        m_currentVoltage = info.kV;
        emit currentVoltageChanged();
    }
    if (m_currentCurrent != info.mA) {
        m_currentCurrent = info.mA;
        emit currentCurrentChanged();
    }
    if (m_temperature != info.tempC) {
        m_temperature = info.tempC;
        emit temperatureChanged();
    }
    if (m_xrayOn != info.xrayOn) {
        m_xrayOn = info.xrayOn;
        emit xrayOnChanged();
    }
    if (m_faultCode != info.faultCode) {
        m_faultCode = info.faultCode;
        emit faultCodeChanged();
    }
}

void RayClientBackend::setConnected(bool c)
{
    if (m_connected != c) {
        m_connected = c;
        emit connectedChanged();
    }
}

void RayClientBackend::setStatusMessage(const QString& msg)
{
    if (m_statusMessage != msg) {
        m_statusMessage = msg;
        emit statusMessageChanged();
    }
}
