#include "displedpaneljsondriver.h"

#include <QJsonDocument>
#include <QJsonObject>
#include <QTcpSocket>
#include <QTimer>

DispLedPanelJsonDriver::DispLedPanelJsonDriver(QString name, QString host, quint16 port, QObject *parent)
    : DisplayDriver(parent)
    , m_name(std::move(name))
    , m_host(std::move(host))
    , m_port(port)
    , m_socket(new QTcpSocket(this))
    , m_reconnectTimer(new QTimer(this))
    , m_keepAliveTimer(new QTimer(this))
{
    connect(m_socket, &QTcpSocket::connected, this, &DispLedPanelJsonDriver::onConnected);
    connect(m_socket, &QTcpSocket::disconnected, this, &DispLedPanelJsonDriver::onDisconnected);
    connect(m_socket, &QTcpSocket::errorOccurred, this, &DispLedPanelJsonDriver::onErrorOccurred);
    connect(m_socket, &QTcpSocket::readyRead, this, &DispLedPanelJsonDriver::onReadyRead);

    m_reconnectTimer->setSingleShot(true);
    connect(m_reconnectTimer, &QTimer::timeout, this, &DispLedPanelJsonDriver::attemptReconnect);

    // the engine ticks at 1 or 10 fps, but only a changed frame goes out from
    // updateFields(); this repeats the last one so LedPanel sees a message
    // at least once a second even when the engine has nothing new
    m_keepAliveTimer->setInterval(250);
    connect(m_keepAliveTimer, &QTimer::timeout, this, &DispLedPanelJsonDriver::onKeepAlive);
    m_keepAliveTimer->start();

    m_socket->connectToHost(m_host, m_port);
}

bool DispLedPanelJsonDriver::isConnected() const
{
    return m_socket->state() == QAbstractSocket::ConnectedState;
}

QByteArray DispLedPanelJsonDriver::buildMessage(bool timing,
                                                const QVector<BoardProgramEngine::RenderedField> &fields)
{
    QJsonObject slotTexts;
    for (const BoardProgramEngine::RenderedField &field : fields) {
        if (!field.slot.isEmpty())
            slotTexts.insert(field.slot, field.text); // the engine already applied "last one wins"
    }
    QJsonObject msg;
    msg.insert(QStringLiteral("v"), 1);
    msg.insert(QStringLiteral("program"), timing ? QStringLiteral("timing") : QStringLiteral("outside"));
    msg.insert(QStringLiteral("fields"), slotTexts);
    QByteArray out = QJsonDocument(msg).toJson(QJsonDocument::Compact); // UTF-8, '\n' escaped in strings
    out.append('\n');
    return out;
}

void DispLedPanelJsonDriver::onConnected()
{
    emit statusMessage(QStringLiteral("connected (%1:%2)").arg(m_host).arg(m_port));
    emit connectionStateChanged(true);
    // the current frame right away - once the engine has produced one (its
    // first tick follows within a second otherwise; no premature empty frame)
    if (m_haveFrame)
        send(buildMessage(m_timing, m_lastFields), true);
}

void DispLedPanelJsonDriver::onDisconnected()
{
    emit statusMessage(QStringLiteral("disconnected"));
    emit connectionStateChanged(false);
    scheduleReconnect();
}

void DispLedPanelJsonDriver::onErrorOccurred()
{
    emit statusMessage(QStringLiteral("error: %1").arg(m_socket->errorString()));
    scheduleReconnect();
}

void DispLedPanelJsonDriver::onReadyRead()
{
    m_bytesReceived += m_socket->readAll().size();
}

void DispLedPanelJsonDriver::scheduleReconnect()
{
    if (!m_active)
        return;
    if (!m_reconnectTimer->isActive())
        m_reconnectTimer->start(kReconnectIntervalMs);
}

void DispLedPanelJsonDriver::attemptReconnect()
{
    if (m_active && m_socket->state() == QAbstractSocket::UnconnectedState)
        m_socket->connectToHost(m_host, m_port);
}

void DispLedPanelJsonDriver::onKeepAlive()
{
    if (!m_active || m_lastSent.isEmpty())
        return;
    if (QDateTime::currentMSecsSinceEpoch() - m_lastSentMs >= kRepeatMs - 50)
        send(m_lastSent, true);
}

void DispLedPanelJsonDriver::setTimingProgram(bool timing)
{
    m_timing = timing; // goes out with the next updateFields() of the same tick
}

void DispLedPanelJsonDriver::updateFields(const QVector<BoardProgramEngine::RenderedField> &fields)
{
    m_lastFields = fields;
    m_haveFrame = true;
    if (m_active)
        send(buildMessage(m_timing, m_lastFields), false);
}

void DispLedPanelJsonDriver::send(const QByteArray &message, bool force)
{
    if (m_socket->state() != QAbstractSocket::ConnectedState)
        return;
    if (!force && message == m_lastSent)
        return;
    if (message.size() > kMaxMessageBytes) {
        emit statusMessage(QStringLiteral("frame too long (%1 B), not sent").arg(message.size()));
        return;
    }
    const qint64 written = m_socket->write(message);
    if (written > 0) {
        m_bytesSent += written;
        m_lastSent = message;
        m_lastSentMs = QDateTime::currentMSecsSinceEpoch();
        m_lastSentAt = QDateTime::currentDateTime();
        m_socket->flush();
    }
}

void DispLedPanelJsonDriver::setActive(bool active)
{
    if (m_active == active)
        return;
    m_active = active;

    if (!m_active) {
        m_lastFields.clear();
        send(buildMessage(m_timing, {}), true); // "fields":{} - the board goes dark
        m_lastSent.clear();
        m_reconnectTimer->stop();
        if (m_socket->state() != QAbstractSocket::UnconnectedState) {
            m_socket->flush();
            m_socket->disconnectFromHost(); // lets the blank frame out before closing
        }
        emit statusMessage(QStringLiteral("deactivated"));
        emit connectionStateChanged(false);
    } else {
        emit statusMessage(QStringLiteral("reactivating"));
        if (m_socket->state() == QAbstractSocket::UnconnectedState)
            m_socket->connectToHost(m_host, m_port);
    }
}
