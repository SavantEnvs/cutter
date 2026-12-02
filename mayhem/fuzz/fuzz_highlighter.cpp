// Fuzzes Cutter's text highlighters over untrusted text: the fallback C syntax highlighter used
// for decompiler output (FallbackSyntaxHighlighter) and the Markdown highlighter (MdHighlighter),
// each run over a QTextDocument holding the input, exactly as test/unit/test_SyntaxHighlighter.cpp
// and test_MdHighlighter.cpp drive them. Byte 0 selects the highlighter.
#include "FuzzEnv.h"
#include "common/MdHighlighter.h"
#include "common/SyntaxHighlighter.h"

#include <QTextDocument>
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
    if (size < 1) {
        return -1;
    }
    const int which = data[0] & 1;
    const QString text = QString::fromUtf8(reinterpret_cast<const char *>(data + 1),
                                           static_cast<qsizetype>(size - 1));
    QTextDocument document;
    if (which == 0) {
        FallbackSyntaxHighlighter highlighter(&document);
        document.setPlainText(text);
        highlighter.rehighlight();
    } else {
        MdHighlighter highlighter(&document);
        document.setPlainText(text);
        highlighter.rehighlight();
    }
    return 0;
}
