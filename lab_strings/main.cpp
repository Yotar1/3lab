// Лабораторная «Символы и строки», вариант 3
// Задача 1 — только char[], без функций <cstring>
// Задача 2 — char[] / можно string для файлов

#include <fstream>
#include <iostream>
#include <string>

#ifdef _WIN32
#include <windows.h>
#endif

static const int MAX_LINE = 100;
static const int MAX_TEXT = 20000;
static const int MAX_WORDS = 500;
static const int MAX_WORD_LEN = 64;

// ---------- UTF-8: длина символа по первому байту ----------
static int utf8Len(unsigned char c) {
    if (c < 0x80) return 1;
    if ((c & 0xE0) == 0xC0) return 2;
    if ((c & 0xF0) == 0xE0) return 3;
    if ((c & 0xF8) == 0xF0) return 4;
    return 1;
}

// Прочитать один символ UTF-8 -> код Unicode, сдвинуть pos
static unsigned int utf8Next(const char* s, int& pos) {
    unsigned char c0 = static_cast<unsigned char>(s[pos]);
    if (c0 == 0) return 0;
    int len = utf8Len(c0);
    unsigned int cp = c0;
    if (len == 2) {
        unsigned char c1 = static_cast<unsigned char>(s[pos + 1]);
        cp = ((c0 & 0x1F) << 6) | (c1 & 0x3F);
    } else if (len == 3) {
        unsigned char c1 = static_cast<unsigned char>(s[pos + 1]);
        unsigned char c2 = static_cast<unsigned char>(s[pos + 2]);
        cp = ((c0 & 0x0F) << 12) | ((c1 & 0x3F) << 6) | (c2 & 0x3F);
    }
    pos += len;
    return cp;
}

static bool isLatinLetter(unsigned int cp) {
    return (cp >= 'A' && cp <= 'Z') || (cp >= 'a' && cp <= 'z');
}

static bool isRussianLetter(unsigned int cp) {
    return (cp >= 0x0410 && cp <= 0x042F) || (cp >= 0x0430 && cp <= 0x044F) || cp == 0x0401 || cp == 0x0451;
}

static bool isDigitCp(unsigned int cp) {
    return cp >= '0' && cp <= '9';
}

static bool isLetterCp(unsigned int cp) {
    return isLatinLetter(cp) || isRussianLetter(cp);
}

static unsigned int toLowerCp(unsigned int cp) {
    if (cp >= 'A' && cp <= 'Z') return cp + 32;
    if (cp >= 0x0410 && cp <= 0x042F) return cp + 32;
    if (cp == 0x0401) return 0x0451;
    return cp;
}

static bool isVowelCp(unsigned int cp) {
    const unsigned int v = toLowerCp(cp);
    if (v >= 'a' && v <= 'z') {
        return v == 'a' || v == 'e' || v == 'i' || v == 'o' || v == 'u' || v == 'y';
    }
    return v == 0x0430 || v == 0x0435 || v == 0x0451 || v == 0x0438 || v == 0x043E
        || v == 0x0443 || v == 0x044A || v == 0x044B || v == 0x044C || v == 0x044D
        || v == 0x044E || v == 0x044F;
}

// Записать Unicode в char[] (UTF-8), вернуть число записанных байт
static int utf8Put(char* out, unsigned int cp) {
    if (cp < 0x80) {
        out[0] = static_cast<char>(cp);
        return 1;
    }
    if (cp < 0x800) {
        out[0] = static_cast<char>(0xC0 | (cp >> 6));
        out[1] = static_cast<char>(0x80 | (cp & 0x3F));
        return 2;
    }
    out[0] = static_cast<char>(0xE0 | (cp >> 12));
    out[1] = static_cast<char>(0x80 | ((cp >> 6) & 0x3F));
    out[2] = static_cast<char>(0x80 | (cp & 0x3F));
    return 3;
}

static int myStrLen(const char* s) {
    int n = 0;
    while (s[n] != '\0') ++n;
    return n;
}

static void myStrCopy(char* dst, const char* src) {
    int i = 0;
    while (src[i] != '\0') {
        dst[i] = src[i];
        ++i;
    }
    dst[i] = '\0';
}

// ---------- Пункт 0: таблица Буква/Код ----------
static void printTable() {
    std::cout << "=== Пункт 0: таблица Буква / Код ===\n\n";

    auto printRange = [](const char* title, unsigned int start, unsigned int end) {
        std::cout << title << ":\n";
        for (unsigned int cp = start; cp <= end; ++cp) {
            char buf[8]{};
            int n = utf8Put(buf, cp);
            buf[n] = '\0';
            std::cout << "  " << buf << " / " << cp << "\n";
        }
        std::cout << "\n";
    };

    printRange("Английский (верхний)", 'A', 'Z');
    printRange("Английский (нижний)", 'a', 'z');
    printRange("Русский (верхний)", 0x0410, 0x042F);
    std::cout << "  Ё / 1025\n\n";
    printRange("Русский (нижний)", 0x0430, 0x044F);
    std::cout << "  ё / 1105\n\n";
    printRange("Цифры", '0', '9');

    const char* punct = " .,;:!?-()\"'«»";
    std::cout << "Знаки препинания:\n";
    for (int i = 0; punct[i] != '\0'; ++i) {
        std::cout << "  " << punct[i] << " / " << static_cast<int>(static_cast<unsigned char>(punct[i])) << "\n";
    }
    std::cout << "\n";
}

// ---------- Задача 1 (вариант 3): удалить гласные, только char[] ----------
static void task1_removeVowels() {
    char input[MAX_LINE + 1];
    char output[MAX_LINE * 3 + 1];

    std::cout << "=== Задача 1: удалить гласные (char[], без cstring) ===\n";
    std::cout << "Введите строку (до " << MAX_LINE << " байт UTF-8): ";
    std::cin.getline(input, MAX_LINE + 1);

    int outPos = 0;
    int pos = 0;
    while (input[pos] != '\0') {
        int before = pos;
        unsigned int cp = utf8Next(input, pos);
        if (cp == 0) break;
        if (!isVowelCp(cp)) {
            int len = pos - before;
            for (int i = 0; i < len; ++i)
                output[outPos++] = input[before + i];
        }
    }
    output[outPos] = '\0';

    std::cout << "Результат: " << output << "\n\n";
}

// Сравнение двух слов (уже в нижнем регистре, байты UTF-8)
static int cmpWords(const char* a, const char* b) {
    int i = 0;
    while (a[i] != '\0' && b[i] != '\0') {
        unsigned char ca = static_cast<unsigned char>(a[i]);
        unsigned char cb = static_cast<unsigned char>(b[i]);
        if (ca != cb) return (ca < cb) ? -1 : 1;
        ++i;
    }
    if (a[i] == '\0' && b[i] == '\0') return 0;
    if (a[i] == '\0') return -1;
    return 1;
}

// Нормализация слова в lower[] (только строчные)
static void wordToLower(const char* word, char* lower) {
    int pos = 0, out = 0;
    while (word[pos] != '\0') {
        int before = pos;
        unsigned int cp = utf8Next(word, pos);
        cp = toLowerCp(cp);
        char buf[8];
        int n = utf8Put(buf, cp);
        for (int i = 0; i < n; ++i) lower[out++] = buf[i];
    }
    lower[out] = '\0';
}

// Извлечь «сырое» слово из текста начиная с i, вернуть конец
static int extractRawWord(const char* text, int start, char* raw) {
    int r = 0;
    int i = start;
    while (text[i] != '\0') {
        int p = i;
        unsigned int cp = utf8Next(text, p);
        if (cp == 0) break;
        bool ok = isLetterCp(cp) || isDigitCp(cp) || cp == '-';
        if (!ok) break;
        while (i < p) raw[r++] = text[i++];
    }
    raw[r] = '\0';
    return i;
}

// Очистка: -Кот -> Кот, ком, -> ком, год123 -> год, 1924-й остаётся
static void cleanWord(const char* raw, char* word) {
    char tmp[MAX_WORD_LEN * 3];
    myStrCopy(tmp, raw);

    int len = myStrLen(tmp);
    // убрать ведущие не-буквоцифры
    int s = 0;
    while (tmp[s] != '\0') {
        int p = s;
        unsigned int cp = utf8Next(tmp, p);
        if (isLetterCp(cp) || isDigitCp(cp)) break;
        s = p;
    }
    if (s > 0) {
        int j = 0;
        for (int i = s; tmp[i] != '\0'; ++i) tmp[j++] = tmp[i];
        tmp[j] = '\0';
    }

    // обрезать хвост: после последней буквы убрать цифры и знаки
    len = myStrLen(tmp);
    int lastLetterEnd = 0;
    int pos = 0;
    while (tmp[pos] != '\0') {
        int before = pos;
        unsigned int cp = utf8Next(tmp, pos);
        if (isLetterCp(cp)) lastLetterEnd = pos;
    }
    tmp[lastLetterEnd] = '\0';

    // убрать конечную пунктуацию (если осталась)
    len = myStrLen(tmp);
    while (len > 0) {
        int p = len - 1;
        while (p > 0 && (static_cast<unsigned char>(tmp[p]) & 0xC0) == 0x80) --p;
        int start = p;
        while (start > 0 && (static_cast<unsigned char>(tmp[start - 1]) & 0xC0) == 0x80) --start;
        unsigned int cp = 0;
        int pos2 = start;
        cp = utf8Next(tmp, pos2);
        if (isLetterCp(cp)) break;
        tmp[start] = '\0';
        len = myStrLen(tmp);
    }

    myStrCopy(word, tmp);
}

// Все буквы слова упорядочены по алфавиту (сравнение кодов в нижнем регистре)
static bool lettersSortedAlpha(const char* wordLower) {
    unsigned int letters[64];
    int n = 0;
    int pos = 0;
    while (wordLower[pos] != '\0') {
        unsigned int cp = utf8Next(wordLower, pos);
        if (isLetterCp(cp)) letters[n++] = toLowerCp(cp);
    }
    if (n <= 1) return n == 1;
    for (int i = 1; i < n; ++i) {
        if (letters[i - 1] > letters[i]) return false;
    }
    return true;
}

static bool sameWord(const char* a, const char* b) {
    return cmpWords(a, b) == 0;
}

static int wordLen(const char* w) {
    return myStrLen(w);
}

// ---------- Задача 2: N самых длинных «алфавитных» слов ----------
static void task2_fromFiles() {
    std::cout << "=== Задача 2: слова из text.txt -> result.txt ===\n";

    int N = 0;
    {
        std::ifstream fin("input.txt");
        if (!fin) {
            std::cout << "Не найден input.txt\n\n";
            return;
        }
        fin >> N;
    }

    char text[MAX_TEXT + 1];
    {
        std::ifstream fin("text.txt", std::ios::binary);
        if (!fin) {
            std::cout << "Не найден text.txt\n\n";
            return;
        }
        fin.read(text, MAX_TEXT);
        int got = static_cast<int>(fin.gcount());
        text[got] = '\0';
    }

    char words[MAX_WORDS][MAX_WORD_LEN * 3];
    char lower[MAX_WORDS][MAX_WORD_LEN * 3];
    int wordCount = 0;

    int i = 0;
    while (text[i] != '\0' && wordCount < MAX_WORDS) {
        int p = i;
        unsigned int cp = utf8Next(text, p);
        if (isLetterCp(cp) || isDigitCp(cp)) {
            char raw[MAX_WORD_LEN * 3];
            i = extractRawWord(text, i, raw);
            char cleaned[MAX_WORD_LEN * 3];
            cleanWord(raw, cleaned);
            if (myStrLen(cleaned) == 0) continue;

            char low[MAX_WORD_LEN * 3];
            wordToLower(cleaned, low);

            if (!lettersSortedAlpha(low)) continue;

            bool dup = false;
            for (int k = 0; k < wordCount; ++k) {
                if (sameWord(lower[k], low)) {
                    dup = true;
                    break;
                }
            }
            if (dup) continue;

            myStrCopy(words[wordCount], cleaned);
            myStrCopy(lower[wordCount], low);
            ++wordCount;
        } else {
            i = p;
        }
    }

    // сортировка по длине (не возрастание = по убыванию)
    for (int a = 0; a < wordCount - 1; ++a) {
        for (int b = a + 1; b < wordCount; ++b) {
            if (wordLen(words[b]) > wordLen(words[a])) {
                char t[MAX_WORD_LEN * 3];
                myStrCopy(t, words[a]); myStrCopy(words[a], words[b]); myStrCopy(words[b], t);
                myStrCopy(t, lower[a]); myStrCopy(lower[a], lower[b]); myStrCopy(lower[b], t);
            }
        }
    }

    int take = N;
    if (take > wordCount) take = wordCount;

    std::ofstream fout("result.txt");
    for (int k = 0; k < take; ++k) {
        fout << words[k] << "\n";
        std::cout << "  " << words[k] << " (len=" << wordLen(words[k]) << ")\n";
    }
    std::cout << "Записано " << take << " слов в result.txt\n\n";
}

int main() {
#ifdef _WIN32
    SetConsoleOutputCP(65001);
    SetConsoleCP(65001);
#endif

    std::cout << "Лабораторная: Символы и строки, вариант 3\n\n";

    printTable();
    task1_removeVowels();
    task2_fromFiles();

    return 0;
}
