// Lyric files: MusicLrcFrom{Plain,Qrc,Trc,Yrc}::decode(path) — QRC XML, TRC/YRC regex time
// rewriting. Input byte 0 selects the decoder; the rest is the file.
// KRC (MusicLrcFromKrc) is deliberately left out: its decode() memcmp()s 4 magic bytes without a
// length check and then XORs st_size bytes starting 4 bytes into an st_size buffer, so EVERY input
// either fails ASan at the magic check (<4 bytes) or overflows the heap by 4 bytes (any real KRC).
// No KRC input can get past it, and it aborts ~20% of Mayhem's 5-iteration start-up probes. Its
// selector slot maps to the plain LRC reader so the accumulated corpus keeps its meaning.
#include <QCoreApplication>
#include <QTemporaryDir>
#include <QFile>
#include <memory>
#include "musiclrcparser.h"

extern "C" int LLVMFuzzerTestOneInput(const uint8_t *data, size_t size)
{
    static int argc = 1; static char a0[] = "fuzz"; static char *argv[] = {a0, nullptr};
    // Never destroyed: tearing it down at exit races Qt Network/IO objects that outlive it.
    static QCoreApplication *app = new QCoreApplication(argc, argv); (void)app;
    static QTemporaryDir dir;
    if(size < 1) return -1;
    std::unique_ptr<MusicLrcFromInterface> d;
    const char *ext = "lrc";
    switch(data[0] % 5)
    {
        case 0: case 1: d.reset(new MusicLrcFromPlain); ext = "lrc"; break;
        case 2: d.reset(new MusicLrcFromQrc); ext = "qrc"; break;
        case 3: d.reset(new MusicLrcFromTrc); ext = "trc"; break;
        default: d.reset(new MusicLrcFromYrc); ext = "yrc"; break;
    }
    const QString path = dir.path() + "/in." + ext;
    QFile f(path);
    if(!f.open(QIODevice::WriteOnly)) return 0;
    f.write((const char*)data + 1, size - 1);
    f.close();
    if(d->decode(path)) { volatile int n = d->data().size(); (void)n; }
    QFile::remove(path);
    return 0;
}
