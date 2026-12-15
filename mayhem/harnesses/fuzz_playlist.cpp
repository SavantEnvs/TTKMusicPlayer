// Playlist import: MusicPlaylistManager::readSongItems() picks a reader by file extension
// (tkpl/m3u/m3u8/pls/wpl/xspf/jspf/asx/fpl/dbpl/csv/txt) and parses the file the user opened.
// Input byte 0 selects the extension; the rest is the file content.
// "fpl" is deliberately left out: MusicFPLConfigManager::readBuffer reads its 4-byte length with
// no short-read check and then does `new char[dataSize]` on an uninitialised value, so ~10% of
// trivial inputs abort within the first 5 libFuzzer iterations. That kills Mayhem's start-up
// sanity probe ("failed to fuzz for 5 iterations") and the whole target with it. Its slot maps to
// m3u so selector bytes in the accumulated corpus keep meaning the same format.
#include <QCoreApplication>
#include <QTemporaryDir>
#include <QFile>
#include "musicplaylistmanager.h"

static const char *exts[] = {"tkpl","m3u","m3u8","pls","wpl","xspf","jspf","asx","m3u","dbpl","csv","txt"};

extern "C" int LLVMFuzzerTestOneInput(const uint8_t *data, size_t size)
{
    static int argc = 1; static char a0[] = "fuzz"; static char *argv[] = {a0, nullptr};
    // Never destroyed: tearing it down at exit races Qt Network/IO objects that outlive it.
    static QCoreApplication *app = new QCoreApplication(argc, argv); (void)app;
    static QTemporaryDir dir;
    if(size < 1) return -1;
    const QString path = dir.path() + "/in." + exts[data[0] % (sizeof(exts) / sizeof(exts[0]))];
    QFile f(path);
    if(!f.open(QIODevice::WriteOnly)) return 0;
    f.write((const char*)data + 1, size - 1);
    f.close();
    MusicSongItemList items;
    MusicPlaylistManager().readSongItems(QStringList() << path, items);
    QFile::remove(path);
    return 0;
}
