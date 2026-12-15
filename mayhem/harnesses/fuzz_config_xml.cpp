// XML config/record files the app loads from its profile directory and from skins:
// TTKAbstractXml::fromByteArray + each manager's readBuffer (skin config, search history,
// download records, FM radio categories). Byte 0 selects the manager; the rest is the XML.
#include <QCoreApplication>
#include "musicbackgroundconfigmanager.h"
#include "musicsongsearchrecordconfigmanager.h"
#include "musicdownloadrecordconfigmanager.h"
#include "musicfmconfigmanager.h"

template <class Manager, class Items>
static void run(const QByteArray &xml)
{
    Manager m;
    if(!m.fromByteArray(xml)) return;
    Items items;
    m.readBuffer(items);
}

extern "C" int LLVMFuzzerTestOneInput(const uint8_t *data, size_t size)
{
    static int argc = 1; static char a0[] = "fuzz"; static char *argv[] = {a0, nullptr};
    // Never destroyed: tearing it down at exit races Qt objects that outlive it.
    static QCoreApplication *app = new QCoreApplication(argc, argv); (void)app;
    if(size < 1) return -1;
    const QByteArray xml((const char*)data + 1, (qsizetype)(size - 1));
    switch(data[0] % 4)
    {
        case 0: run<MusicSkinConfigManager, MusicSkinItem>(xml); break;
        case 1: run<MusicSongSearchRecordConfigManager, MusicSearchRecordList>(xml); break;
        case 2: run<MusicDownloadRecordConfigManager, MusicSongList>(xml); break;
        default: run<MusicFMConfigManager, MusicFMCategoryList>(xml); break;
    }
    return 0;
}
