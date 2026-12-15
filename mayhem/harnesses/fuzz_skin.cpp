// Skin packages (.ttkskn / Thunder skins, zip archives the user installs): MusicExtractManager's
// in-memory readers outputSkin / outputThunderSkin / outputData — vendored minizip (ttkzip) unzip
// plus the skin XML and image decode. outputBinary is left out on purpose: it writes archive
// entries to disk under their stored names, so one input could leave files behind for the next.
// Byte 0 selects the reader; the rest is the archive.
#include <QGuiApplication>
#include <QTemporaryDir>
#include <QFile>
#include <QPixmap>
#include "musicextractmanager.h"
#include "musicbackgroundconfigmanager.h"

extern "C" int LLVMFuzzerTestOneInput(const uint8_t *data, size_t size)
{
    static int argc = 1; static char a0[] = "fuzz"; static char *argv[] = {a0, nullptr};
    // QPixmap needs a QGuiApplication; the offscreen platform needs no display.
    static QGuiApplication *app = (qputenv("QT_QPA_PLATFORM", "offscreen"), new QGuiApplication(argc, argv)); (void)app;
    static QTemporaryDir dir;
    if(size < 1) return -1;
    const QString path = dir.path() + "/in.skn";
    QFile f(path);
    if(!f.open(QIODevice::WriteOnly)) return 0;
    f.write((const char*)data + 1, size - 1);
    f.close();
    switch(data[0] % 3)
    {
        case 0: { MusicBackgroundImage image; MusicExtractManager::outputSkin(&image, path); break; }
        case 1: { QPixmap image; MusicExtractManager::outputThunderSkin(image, path); break; }
        default: { QByteArray out; MusicExtractManager::outputData(out, path); break; }
    }
    QFile::remove(path);
    return 0;
}
