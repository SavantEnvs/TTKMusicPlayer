// DLNA device-description XML (sent by LAN renderers to QDlnaClient): QDlnaXml::fromString,
// then the tag/service lookups the client performs on it.
#include <QString>
#include "qdlnaxml.h"

extern "C" int LLVMFuzzerTestOneInput(const uint8_t *data, size_t size)
{
    QDlnaXml x;
    // QDlnaClient lower-cases tag names before parsing the reply; do the same.
    if(!x.fromString(x.tagNameToLower(QString::fromUtf8((const char*)data, (qsizetype)size)))) return 0;
    (void)x.readTagNameValue("friendlyName");
    (void)x.readTagNameValue("URLBase");
    (void)x.readServiceTag("AVTransport", "serviceList");
    (void)x.readServiceTag("RenderingControl", "serviceList");
    (void)x.toString();
    return 0;
}
