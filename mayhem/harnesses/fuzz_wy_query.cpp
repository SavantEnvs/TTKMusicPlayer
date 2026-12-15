// NetEase (WY) music-service replies: the fuzz input is the HTTP response body that
// MusicWYQuery{Song,NewSong}Request::downloadFinished() reads from its QNetworkReply, walks as JSON,
// and turns into song records (incl. ReqWYInterface::makeCoverPixmapUrl on "pic_str").
// Byte 0 selects the request class. The query runs in Meta mode, which is the app's own mode for
// metadata-only lookups and skips the follow-up network requests a full query would make.
#include <QCoreApplication>
#include <QNetworkReply>
#include <QBuffer>
#include <cstring>
#include "musicwyquerysongrequest.h"

class FakeReply : public QNetworkReply
{
public:
    explicit FakeReply(const QByteArray &body) : m_body(body)
    {
        setOpenMode(QIODevice::ReadOnly);
        setError(QNetworkReply::NoError, {});
        setFinished(true);
    }
    void abort() override {}
    qint64 bytesAvailable() const override { return m_body.size() - m_pos + QIODevice::bytesAvailable(); }
    bool isSequential() const override { return true; }
protected:
    qint64 readData(char *data, qint64 max) override
    {
        const qint64 n = qMin(max, (qint64)m_body.size() - m_pos);
        if(n <= 0) return -1;
        memcpy(data, m_body.constData() + m_pos, n);
        m_pos += n;
        return n;
    }
private:
    QByteArray m_body;
    qint64 m_pos = 0;
};

template <class Base>
class Feed : public Base
{
public:
    void feed(const QByteArray &body)
    {
        this->setQueryMode(MusicAbstractQueryRequest::QueryMode::Meta);
        this->m_reply = new FakeReply(body);
        this->downloadFinished();
    }
};

extern "C" int LLVMFuzzerTestOneInput(const uint8_t *data, size_t size)
{
    static int argc = 1; static char a0[] = "fuzz"; static char *argv[] = {a0, nullptr};
    // Never destroyed: tearing it down at exit races Qt Network/IO objects that outlive it.
    static QCoreApplication *app = new QCoreApplication(argc, argv); (void)app;
    if(size < 1) return -1;
    const QByteArray body((const char*)data + 1, (qsizetype)(size - 1));
    if(data[0] & 1) { Feed<MusicWYQuerySongRequest> r; r.feed(body); }
    else            { Feed<MusicWYQueryNewSongRequest> r; r.feed(body); }
    QCoreApplication::sendPostedEvents(nullptr, QEvent::DeferredDelete);
    return 0;
}
