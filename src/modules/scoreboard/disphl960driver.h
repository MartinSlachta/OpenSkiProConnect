#pragma once

#include "displaydriver.h"

#include <QByteArray>
#include <QDateTime>
#include <QMap>
#include <QString>

class QTcpSocket;
class QTimer;

// Driver for the TAG Heuer "HL960" protocol (HL960 / HL990 boards in the
// informatic mode, code 000; also understood by Adon4Vola):
//
//     STX 'L' <digit> TAB <text> TAB CR LF
//
// 'L0' is display 1 ... 'L9' display 10, so board line N of the line
// program goes out as 'L' (N-1); lines above 10 cannot be addressed and
// are skipped. The text in the spec is "A YYY XX XX XX" (bib + time), but
// the board just shows the text, so any rule layout works.
//
// The text of a line is always exactly 6 characters (Mako 2026-12-03; the
// 6-digit board m ss hh with one leading position, e.g. " 10235"; Adon4Vola
// shows the last 5 of L0). Fields beyond character 6 are clipped. The boards are 7-segment flip digits, so only '0'-'9' and space
// are sent: BoardProgramEngine::setDigitsOnly removes ':' '.' ',' before
// the text is fitted to the field; the driver turns anything else into a
// space (buildFrame() itself only makes the text ASCII). The physical
// HL960 is RS-232 (9600 8N1, Xon/Xoff); this driver talks TCP, so a serial
// board needs a serial-to-TCP converter (or Adon4Vola, which listens on TCP).
//
// Like the other drivers: fields sharing a line are composed first, only
// lines whose text changed are sent, a line that lost all its fields gets
// one blank frame.
class DispHl960Driver : public DisplayDriver
{
    Q_OBJECT

public:
    DispHl960Driver(QString name, QString host, quint16 port, QObject *parent = nullptr);

    QString name() const { return m_name; }
    QString host() const { return m_host; }
    quint16 port() const { return m_port; }
    bool isConnected() const override;

    qint64 bytesSent() const override { return m_bytesSent; }
    qint64 bytesReceived() const override { return m_bytesReceived; }
    QDateTime lastSentAt() const override { return m_lastSentAt; }

    // One frame for board line `line` (1-10), exposed for the tests.
    static QByteArray buildFrame(int line, const QString &text);

public slots:
    void updateFields(const QVector<BoardProgramEngine::RenderedField> &fields) override;
    // Inactive: blanks every previously-shown line, then disconnects and
    // stops auto-reconnecting until reactivated.
    void setActive(bool active) override;

private slots:
    void onConnected();
    void onDisconnected();
    void onErrorOccurred();
    void onReadyRead();
    void attemptReconnect();

private:
    void scheduleReconnect();
    void sendSnapshot();

    QString m_name;
    QString m_host;
    quint16 m_port;

    QTcpSocket *m_socket;
    QTimer *m_reconnectTimer;
    QVector<BoardProgramEngine::RenderedField> m_lastFields;
    QMap<int, QString> m_lastSentLineContent;
    bool m_active = true;

    qint64 m_bytesSent = 0;
    qint64 m_bytesReceived = 0;
    QDateTime m_lastSentAt;

    static constexpr int kMaxLines = 10;
    static constexpr int kPayloadLen = 6;
    static constexpr int kReconnectIntervalMs = 2000;
};
