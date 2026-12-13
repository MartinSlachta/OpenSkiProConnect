#include "disphl960driver.h"

#include <QSet>
#include <QTcpSocket>
#include <QTimer>

namespace {

QString fitField(const QString &value, int width)
{
    QString v = value;
    if (v.size() > width)
        v = v.left(width);
    return v.leftJustified(width, QLatin1Char(' '));
}

// ASCII only: diacritics dropped (decomposition), anything else non-ASCII
// becomes '?'; control characters would break the framing, so spaces.
QByteArray toBoardText(const QString &text)
{
    QByteArray out;
    out.reserve(text.size());
    for (const QChar ch : text) {
        QChar c = ch;
        const QString d = ch.decomposition();
        if (!d.isEmpty())
            c = d.at(0);
        const ushort u = c.unicode();
        if (u < 0x20)
            out.append(' ');
        else if (u < 0x7F)
            out.append(char(u));
        else
            out.append('?');
    }
    return out;
}

// The HL960 boards are 7-segment flip digits: only '0'-'9' and space. The
// separators are removed and the text aligned by BoardProgramEngine
// (setDigitsOnly, the field width = number of digits); here only a last
// safety net: anything else that still arrives becomes a space.
QString digitsOnly(const QString &text)
{
    QString out = text;
    for (QChar &c : out) {
        if (c < QLatin1Char('0') || c > QLatin1Char('9'))
            c = QLatin1Char(' ');
    }
    return out;
}

} // namespace

DispHl960Driver::DispHl960Driver(QString name, QString host, quint16 port, QObject *parent)
    : DisplayDriver(parent)
    , m_name(std::move(name))
    , m_host(std::move(host))
    , m_port(port)
    , m_socket(new QTcpSocket(this))
    , m_reconnectTimer(new QTimer(this))
{
    connect(m_socket, &QTcpSocket::connected, this, &DispHl960Driver::onConnected);
    connect(m_socket, &QTcpSocket::disconnected, this, &DispHl960Driver::onDisconnected);
    connect(m_socket, &QTcpSocket::errorOccurred, this, &DispHl960Driver::onErrorOccurred);
    connect(m_socket, &QTcpSocket::readyRead, this, &DispHl960Driver::onReadyRead);

    m_reconnectTimer->setSingleShot(true);
    connect(m_reconnectTimer, &QTimer::timeout, this, &DispHl960Driver::attemptReconnect);

    m_socket->connectToHost(m_host, m_port);
}

bool DispHl960Driver::isConnected() const
{
    return m_socket->state() == QAbstractSocket::ConnectedState;
}

void DispHl960Driver::onConnected()
{
    emit statusMessage(QStringLiteral("connected (%1:%2)").arg(m_host).arg(m_port));
    emit connectionStateChanged(true);
    m_lastSentLineContent.clear();
    sendSnapshot();
}

void DispHl960Driver::onDisconnected()
{
    emit statusMessage(QStringLiteral("disconnected"));
    emit connectionStateChanged(false);
    scheduleReconnect();
}

void DispHl960Driver::onErrorOccurred()
{
    emit statusMessage(QStringLiteral("error: %1").arg(m_socket->errorString()));
    scheduleReconnect();
}

void DispHl960Driver::onReadyRead()
{
    m_bytesReceived += m_socket->readAll().size();
}

void DispHl960Driver::scheduleReconnect()
{
    if (!m_active)
        return;
    if (!m_reconnectTimer->isActive())
        m_reconnectTimer->start(kReconnectIntervalMs);
}

void DispHl960Driver::attemptReconnect()
{
    if (m_active && m_socket->state() == QAbstractSocket::UnconnectedState)
        m_socket->connectToHost(m_host, m_port);
}

void DispHl960Driver::updateFields(const QVector<BoardProgramEngine::RenderedField> &fields)
{
    m_lastFields = fields;
    sendSnapshot();
}

void DispHl960Driver::setActive(bool active)
{
    if (m_active == active)
        return;
    m_active = active;

    if (!m_active) {
        m_lastFields.clear();
        sendSnapshot(); // blanks every previously-shown line while still connected
        m_reconnectTimer->stop();
        if (m_socket->state() != QAbstractSocket::UnconnectedState)
            m_socket->close();
        emit statusMessage(QStringLiteral("deactivated"));
        emit connectionStateChanged(false);
    } else {
        emit statusMessage(QStringLiteral("reactivating"));
        m_socket->connectToHost(m_host, m_port);
    }
}

QByteArray DispHl960Driver::buildFrame(int line, const QString &text)
{
    QByteArray frame;
    frame.append(char(0x02)); // STX
    frame.append('L');
    frame.append(char('0' + qBound(1, line, kMaxLines) - 1)); // line 1 = L0
    frame.append(char(0x09));
    frame.append(toBoardText(text));
    frame.append(char(0x09));
    frame.append(char(0x0D));
    frame.append(char(0x0A));
    return frame;
}

void DispHl960Driver::sendSnapshot()
{
    if (m_socket->state() != QAbstractSocket::ConnectedState)
        return;

    // Every line is exactly kPayloadLen (6) characters; fields are clipped to it.
    QMap<int, QString> lineBuffers;
    for (const BoardProgramEngine::RenderedField &field : m_lastFields) {
        if (field.line < 1 || field.line > kMaxLines)
            continue;
        const int startChar = qMax(1, field.startChar);
        const int endChar = qMin(kPayloadLen, field.endChar);
        const int width = endChar - startChar + 1;
        if (width <= 0)
            continue;

        QString &buffer = lineBuffers[field.line];
        if (buffer.isEmpty())
            buffer = QString(kPayloadLen, QLatin1Char(' '));
        const QString fitted = digitsOnly(fitField(field.text, width));
        for (int i = 0; i < width; ++i)
            buffer[startChar - 1 + i] = fitted.at(i);
    }

    // A line that had content but has no field now: one blank frame.
    QSet<int> blanked;
    for (auto it = m_lastSentLineContent.constBegin(); it != m_lastSentLineContent.constEnd(); ++it) {
        if (!lineBuffers.contains(it.key())) {
            lineBuffers[it.key()] = QString(kPayloadLen, QLatin1Char(' '));
            blanked.insert(it.key());
        }
    }

    qint64 sentThisRound = 0;
    QMap<int, QString> newSentContent;
    for (auto it = lineBuffers.constBegin(); it != lineBuffers.constEnd(); ++it) {
        if (m_lastSentLineContent.value(it.key()) != it.value()
            || !m_lastSentLineContent.contains(it.key()))
            sentThisRound += m_socket->write(buildFrame(it.key(), it.value()));
        if (!blanked.contains(it.key()))
            newSentContent.insert(it.key(), it.value());
    }
    m_lastSentLineContent = newSentContent;

    if (sentThisRound > 0) {
        m_socket->flush();
        m_lastSentAt = QDateTime::currentDateTime();
    }
    m_bytesSent += sentThisRound;
}
