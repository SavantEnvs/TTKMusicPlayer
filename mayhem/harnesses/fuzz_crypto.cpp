// mdII string decoder: TTK::Algorithm::mdII(data, key, false) = TTKCryptographicHash::decrypt
// (base64 decode + XXTEA). The app runs it on values from music-service JSON replies:
// musicunityqueryinterface.cpp:496-525 (module "base"/"body"/"ua", header values) and
// musicpvcounterrequest.cpp:60-67 (server "base"/"body"), all with MDII_URL_KEY, and on its
// built-in MDII_SHR_KEY / MDII_UA_KEY constants. TTKRun's GenerateUrl tool (toolurl.cpp:45)
// decodes user-typed text with a user-typed key.
// Only the decoders the app reaches are fuzzed here; the QAlgorithm AES/DES decrypt wrappers
// have no caller in the app.
// Layout: byte 0 selects the key (0 URL, 1 SHR, 2 UA, 3 key from input); for 3, byte 1 is the
// key length and the key follows. The rest is the encoded string.
#include <QByteArray>
#include <QString>
#include <string>
#include "musicalgorithmutils.h"
#include "ttkcryptographichash.h"

extern "C" int LLVMFuzzerTestOneInput(const uint8_t *data, size_t size)
{
    if(size < 1) return -1;
    const int op = data[0] % 4;
    data += 1; size -= 1;
    switch(op)
    {
        case 0: (void)TTK::Algorithm::mdII(QString::fromUtf8((const char*)data, (qsizetype)size), false); break;
        case 1: (void)TTK::Algorithm::mdII(QString::fromUtf8((const char*)data, (qsizetype)size), MDII_SHR_KEY, false); break;
        case 2: (void)TTK::Algorithm::mdII(QString::fromUtf8((const char*)data, (qsizetype)size), MDII_UA_KEY, false); break;
        default:
        {
            if(size < 1) return -1;
            size_t klen = data[0];
            data += 1; size -= 1;
            if(klen > size) klen = size;
            const std::string key((const char*)data, klen);   // NUL-terminated for the const char* API
            const QString in = QString::fromUtf8((const char*)data + klen, (qsizetype)(size - klen));
            (void)TTKCryptographicHash().decrypt(in, key.c_str());
            break;
        }
    }
    return 0;
}
