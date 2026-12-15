// Known-answer functional checks over the same parsers the fuzz targets exercise, built with the
// project's normal flags. Each case prints "PASS <name>" or "FAIL <name>"; mayhem/test.sh counts them.
#include <QCoreApplication>
#include <QTemporaryDir>
#include <QFile>
#include <cstdio>
#include <cstring>
#include <string>
#include "musicplaylistmanager.h"
#include "musiclrcparser.h"
#include "cueparser.h"
#include "qdlnaxml.h"
#include "http_parser.h"

static int failures = 0;
static void check(const char *name, bool ok)
{
    printf("%s %s\n", ok ? "PASS" : "FAIL", name);
    if(!ok) ++failures;
}

static QString writeFile(const QTemporaryDir &dir, const QString &name, const QByteArray &body)
{
    const QString path = dir.path() + "/" + name;
    QFile f(path);
    f.open(QIODevice::WriteOnly);
    f.write(body);
    f.close();
    return path;
}

static std::string g_url, g_hfield, g_hvalue;
static bool g_complete = false;
static int on_url(http_parser *, const char *at, size_t n) { g_url.append(at, n); return 0; }
static int on_hf(http_parser *, const char *at, size_t n) { g_hfield.append(at, n); return 0; }
static int on_hv(http_parser *, const char *at, size_t n) { g_hvalue.append(at, n); return 0; }
static int on_done(http_parser *) { g_complete = true; return 0; }

int main(int argc, char **argv)
{
    QCoreApplication app(argc, argv);
    QTemporaryDir dir;

    {   // M3U playlist
        const QString path = writeFile(dir, "list.m3u",
            "#EXTM3U\n#EXTINF:123,Artist - Title\n/music/a.mp3\n#EXTINF:5,B\n/music/b.flac\n");
        MusicSongItemList items;
        MusicPlaylistManager().readSongItems(QStringList() << path, items);
        check("m3u_items", items.count() == 1);
        check("m3u_songs", items.count() == 1 && items[0].m_songs.count() == 2);
        check("m3u_path", items.count() == 1 && items[0].m_songs.count() == 2
                          && items[0].m_songs[1].path() == "/music/b.flac");
    }
    {   // plain lyrics
        const QString path = writeFile(dir, "a.lrc", "[00:01.00]hello world\n");
        MusicLrcFromPlain d;
        check("lrc_plain", d.decode(path) && d.data() == QByteArray("[00:01.00]hello world\n"));
        MusicLrcFromKrc k;
        const QString bad = writeFile(dir, "b.krc", "not a krc file");
        check("krc_reject", !k.decode(bad));
    }
    {   // CUE sheet
        const QByteArray cue =
            "PERFORMER \"Band\"\nTITLE \"Album\"\nFILE \"album.flac\" WAVE\n"
            "  TRACK 01 AUDIO\n    TITLE \"One\"\n    INDEX 01 00:00:00\n"
            "  TRACK 02 AUDIO\n    TITLE \"Two\"\n    INDEX 01 03:00:00\n";
        CueParser p;
        p.loadData(cue);
        check("cue_count", p.count() == 2);
        check("cue_title", p.count() == 2 && p.info(2).value(Qmmp::TITLE) == "Two");
        check("cue_album", p.count() == 2 && p.info(1).value(Qmmp::ALBUM) == "Album");
        check("cue_offset", p.count() == 2 && p.offset(2) == 180000);
    }
    {   // DLNA device description
        QDlnaXml x;
        const bool ok = x.fromString(x.tagNameToLower(
            "<ROOT><URLBase>http://10.0.0.2:80</URLBase><device><friendlyName>TV</friendlyName></device></ROOT>"));
        check("dlna_parse", ok);
        check("dlna_lower", x.readTagNameValue("friendlyname") == "TV");
        check("dlna_urlbase", x.readTagNameValue("urlbase") == "http://10.0.0.2:80");
    }
    {   // HTTP request parsing
        http_parser_settings s = {};
        s.on_url = on_url; s.on_header_field = on_hf; s.on_header_value = on_hv; s.on_message_complete = on_done;
        http_parser p;
        http_parser_init(&p, HTTP_REQUEST);
        const char req[] = "GET /music/list?id=7 HTTP/1.1\r\nHost: player\r\n\r\n";
        const size_t n = http_parser_execute(&p, &s, req, strlen(req));
        check("http_consumed", n == strlen(req) && HTTP_PARSER_ERRNO(&p) == HPE_OK);
        check("http_method", p.method == HTTP_GET);
        check("http_url", g_url == "/music/list?id=7");
        check("http_header", g_hfield == "Host" && g_hvalue == "player");
        check("http_complete", g_complete);
    }
    return failures ? 1 : 0;
}
