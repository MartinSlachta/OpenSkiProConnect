#pragma once

#include "displaydriver.h"

#include <QByteArray>
#include <QDateTime>
#include <QString>

class QTcpSocket;
class QTimer;

// Driver for the "LED panel (JSON)" protocol (dispLedPanelJson) - the LedPanel
// application of the colorlight-led-panel project, which draws on a
// Colorlight LED board (spec: colorlight-led-panel/docs/ospc-led-json-driver.md).
// Connect decides WHAT is shown (rules, triggers, programs), LedPanel decides
// WHERE and HOW (pixels, font, colours, alignment, scrolling).
//
// TCP client, one JSON object per line, UTF-8, terminated by '\n':
//
//     {"v":1,"program":"timing","fields":{"bib":"12","name":"ŠLACHTA Martin"}}
//
// "program" is "timing" or "outside" (the engine's active program), "fields"
// maps the slot names of the rules to their raw text (BoardProgramEngine in
// raw-text mode). Always a whole frame: every slot of the active program.
// Sent when the frame changes, and the same frame again at least once a
// second (LedPanel reports an input failure after 5 s without a message);
// right after connecting too. Deactivating sends "fields":{} (blank board)
// and disconnects. LedPanel sends nothing back - received bytes are only
// counted. No brightness (LedPanel sets it).
class DispLedPanelJsonDriver : public DisplayDriver
{
    Q_OBJECT

public:
    DispLedPanelJsonDriver(QString name, QString host, quint16 port, QObject *parent = nullptr);

    QString name() const { return m_name; }
    QString host() const { return m_host; }
    quint16 port() const { return m_port; }
    bool isConnected() const override;

    qint64 bytesSent() const override { return m_bytesSent; }
    qint64 bytesReceived() const override { return m_bytesReceived; }
    QDateTime lastSentAt() const override { return m_lastSentAt; }

    // One message (with the trailing '\n'), exposed for the tests.
    static QByteArray buildMessage(bool timing, const QVector<BoardProgramEngine::RenderedField> &fields);

    static constexpr quint16 kDefaultPort = 5002;

public slots:
    void updateFields(const QVector<BoardProgramEngine::RenderedField> &fields) override;
    void setActive(bool active) override;
    void setTimingProgram(bool timing) override;

private slots:
    void onConnected();
    void onDisconnected();
    void onErrorOccurred();
    void onReadyRead();
    void attemptReconnect();
    void onKeepAlive();

private:
    void scheduleReconnect();
    void send(const QByteArray &message, bool force);

    QString m_name;
    QString m_host;
    quint16 m_port;

    QTcpSocket *m_socket;
    QTimer *m_reconnectTimer;
    QTimer *m_keepAliveTimer;
    QVector<BoardProgramEngine::RenderedField> m_lastFields;
    bool m_timing = true;
    bool m_haveFrame = false;
    bool m_active = true;
    QByteArray m_lastSent;
    qint64 m_lastSentMs = 0;

    qint64 m_bytesSent = 0;
    qint64 m_bytesReceived = 0;
    QDateTime m_lastSentAt;

    static constexpr int kMaxMessageBytes = 64 * 1024;
    static constexpr int kRepeatMs = 1000;
    static constexpr int kReconnectIntervalMs = 2000;
};
