// Fuzzes the console search bar: SearchableTextEdit::search (plain and regex) and the
// findNext/findPrev/findLast/clearSearch navigation over the match list — the code fixed
// upstream in d8a8964504 (infinite loop on empty regex matches, modulo by zero on no matches).
//
// Input layout: byte 0 = SearchOption bits, byte 1 = navigation script length N,
// next N bytes = navigation ops, then UTF-8 "pattern\0document text".
#include "FuzzEnv.h"
#include "CutterSearchable.h"
#include "SearchableTextEdit.h"

#include <cstddef>
#include <cstdint>

extern "C" int LLVMFuzzerInitialize(int *, char ***)
{
    cutterFuzzInit();
    return 0;
}

extern "C" int LLVMFuzzerTestOneInput(const uint8_t *data, size_t size)
{
    cutterFuzzInit();
    if (size < 2) {
        return -1;
    }
    const int options = data[0];
    size_t navLen = data[1];
    data += 2;
    size -= 2;
    if (navLen > size) {
        navLen = size;
    }
    const uint8_t *nav = data;
    data += navLen;
    size -= navLen;

    const QByteArray rest(reinterpret_cast<const char *>(data), static_cast<qsizetype>(size));
    const qsizetype sep = rest.indexOf('\0');
    const QString pattern = QString::fromUtf8(sep < 0 ? rest : rest.left(sep));
    const QString text = sep < 0 ? QString() : QString::fromUtf8(rest.mid(sep + 1));

    SearchableTextEdit edit;
    edit.resize(400, 300);
    edit.setPlainText(text);
    edit.search(pattern, options);
    for (size_t i = 0; i < navLen; ++i) {
        switch (nav[i] % 6) {
        case 0:
            edit.findNext();
            break;
        case 1:
            edit.findPrev();
            break;
        case 2:
            edit.findLast();
            break;
        case 3:
            edit.clearSearch();
            break;
        case 4:
            edit.highlightMatches();
            break;
        case 5:
            edit.search(pattern, options ^ nav[i]);
            break;
        }
    }
    return 0;
}
