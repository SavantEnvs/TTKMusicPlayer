// CUE sheets: qmmp's CueParser (used for .cue files and embedded cuesheets) on raw bytes.
#include <QByteArray>
#include "cueparser.h"

extern "C" int LLVMFuzzerTestOneInput(const uint8_t *data, size_t size)
{
    // The CueParser(const QByteArray&) constructor never allocates its private data (upstream bug:
    // it always crashes), so use the default constructor + loadData().
    CueParser p;
    p.loadData(QByteArray((const char*)data, (qsizetype)size));
    const int n = p.count();
    for(int i = 1; i <= n; ++i)
    {
        (void)p.info(i); (void)p.offset(i); (void)p.duration(i); (void)p.file(i); (void)p.url(i);
    }
    (void)p.createPlayList();
    return 0;
}
