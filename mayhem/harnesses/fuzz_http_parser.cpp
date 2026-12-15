// Embedded DLNA file server (qhttpserver): the fuzz input is the byte stream a LAN peer sends to the
// port QDlnaFileServer::start() listens on (0.0.0.0:11111). It goes through the app's own entry point,
// QHttpConnection::parseRequest() -> QHttpConnectionPrivate::parseRequest() -> http_parser_execute()
// with the connection's callbacks (MessageBegin/Url/HeaderField/HeaderValue/HeadersComplete with
// http_parser_parse_url + createUrl/Body/MessageComplete), in request mode like the server
// (qhttpconnection.cpp:61). Each request is then answered by QDlnaFileServer::handleRequest, the
// slot the app connects to newRequest, serving files from a scratch prefix directory.
// No real network: MemSocket is a QTcpSocket that serves the input from memory and swallows writes.
// Byte 0 picks the size of the chunks the input arrives in (0 = all at once), so the parser's resume
// paths across reads run too; the rest is the stream.
#include <QCoreApplication>
#include <QTcpSocket>
#include <QDir>
#include <QFile>
#include <cstdint>
#include <cstdlib>
#include <cstring>
#include <unordered_set>
#include <vector>
#include "qhttpconnection.h"
#include "qhttprequest.h"
#include "qhttpresponse.h"
#include "qdlnafileserver.h"

class MemSocket : public QTcpSocket
{
public:
    explicit MemSocket(const QByteArray &data) : m_data(data)
    {
        QIODevice::open(QIODevice::ReadWrite | QIODevice::Unbuffered);
    }
    // Make the next n bytes of the stream available, like one network read.
    void arrive(qint64 n) { m_limit = qMin<qint64>(m_data.size(), m_limit + n); }
    bool done() const { return m_limit >= m_data.size(); }
    qint64 bytesAvailable() const override { return m_limit - m_pos; }
    bool isSequential() const override { return true; }
protected:
    qint64 readData(char *data, qint64 max) override
    {
        const qint64 n = qMin(max, m_limit - m_pos);
        if(n <= 0) return 0;
        memcpy(data, m_data.constData() + m_pos, n);
        m_pos += n;
        return n;
    }
    qint64 writeData(const char *, qint64 len) override { return len; }
private:
    QByteArray m_data;
    qint64 m_limit = 0, m_pos = 0;
};

// QHttpConnectionPrivate::MessageBegin creates each QHttpRequest WITHOUT a parent (the comment there:
// "its memory management is the responsibility of the user of the library"), and a request whose
// headers never complete is never handed to anyone. To free every request after each input, record the
// QObjects created while an input runs through Qt's public object hooks (qtHookData, the hook table
// Qt exports for debugging tools; slots 3/4 are QHooks::AddQObject/RemoveQObject) and delete the
// QHttpRequests among them.
extern "C" quintptr qtHookData[];
static std::unordered_set<QObject*> *g_born;
static void onAdd(QObject *o) { if(g_born) g_born->insert(o); }
static void onRemove(QObject *o) { if(g_born) g_born->erase(o); }

static QString makePrefix()
{
    // Scratch prefix dir (in $TMPDIR) with one file, so both the 200 and 404 branches of
    // handleRequest are reachable. Created once; only read afterwards.
    QByteArray tmpl = (qEnvironmentVariable("TMPDIR", "/tmp") + "/ttkhttpXXXXXX").toLocal8Bit();
    if(!mkdtemp(tmpl.data())) return QString("/nonexistent");
    const QString dir = QString::fromLocal8Bit(tmpl);
    QFile f(dir + "/a.mp3");
    if(f.open(QIODevice::WriteOnly)) { f.write("ID3\x03\0\0\0\0\0\0", 10); f.close(); }
    return dir;
}

extern "C" int LLVMFuzzerTestOneInput(const uint8_t *data, size_t size)
{
    static int argc = 1; static char a0[] = "fuzz"; static char *argv[] = {a0, nullptr};
    // Never destroyed: tearing it down at exit races Qt Network/IO objects that outlive it.
    static QCoreApplication *app = new QCoreApplication(argc, argv); (void)app;
    // Never listens: only its handleRequest slot is used. Its prefix is set once and not changed.
    static QDlnaFileServer *server = [] {
        QDlnaFileServer *s = new QDlnaFileServer;
        s->setPrefixPath(makePrefix());
        return s;
    }();
    static bool hooked = [] { qtHookData[3] = (quintptr)&onAdd; qtHookData[4] = (quintptr)&onRemove; return true; }();
    (void)hooked;
    if(size < 1) return -1;

    std::unordered_set<QObject*> born;
    g_born = &born;

    const qint64 chunk = data[0] ? data[0] : (qint64)size;
    MemSocket *socket = new MemSocket(QByteArray((const char*)data + 1, (qsizetype)(size - 1)));
    QHttpConnection *connection = new QHttpConnection(socket);
    QObject::connect(connection, SIGNAL(newRequest(QHttpRequest*, QHttpResponse*)),
                     server, SLOT(handleRequest(QHttpRequest*, QHttpResponse*)));
    while(!socket->done())
    {
        socket->arrive(chunk);
        QMetaObject::invokeMethod(connection, "parseRequest", Qt::DirectConnection);
    }
    // Responses delete themselves (deleteLater) once handleRequest ends them. Then free the connection
    // first (that drops each request's destroyed() -> invalidateRequest() link to it), the requests,
    // and the socket, and drain anything else they deferred.
    QCoreApplication::sendPostedEvents(nullptr, QEvent::DeferredDelete);
    delete connection;
    std::vector<QObject*> requests;
    for(QObject *o : born) if(qobject_cast<QHttpRequest*>(o)) requests.push_back(o);
    for(QObject *o : requests) if(born.count(o)) delete o;
    delete socket;
    QCoreApplication::sendPostedEvents(nullptr, QEvent::DeferredDelete);
    g_born = nullptr;
    return 0;
}
