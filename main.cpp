#define WIN32_LEAN_AND_MEAN
#define NOMINMAX
#include <windows.h>
#include <fcntl.h>
#include <io.h>

#include <iostream>
#include <string>

#include "text.h"

using namespace std;

int main() {
#ifdef _WIN32
    SetConsoleOutputCP(CP_UTF8);
    _setmode(_fileno(stdout), _O_BINARY);
#endif

    const string line = "The book that you lent me was fascinating. Don't stop -- it's well-known!";
    auto toks = tokenize(line);

    for (size_t k = 0; k < toks.size(); ++k) {
        cout << k << " [" << toks[k].text << "]";
        if (toks[k].kind == Token::Kind::punctuation) cout << " 标点";
        if (toks[k].kind == Token::Kind::nonascii)     cout << " 非ASCII";
        cout << endl;
    }
    cout << "共 " << toks.size() << " 个 token" << endl;
    return 0;
}