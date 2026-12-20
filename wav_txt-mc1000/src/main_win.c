/* main_win.c -- MC 1000 WAV <-> BASIC texto, aplicativo Win32.
 *
 * Converte programa BASIC gravado em fita (o bloco que o comando
 * LOAD le, sem aspas) de WAV para listagem em TXT e de volta,
 * tokenizando pela tabela da ROM MC-1000B -- que e a mesma da
 * MC-1000A (96 tokens originais + CIRCLE BEEP NOBEEP GR6 COLOR2
 * HGR2 CLEAR2 TSAVE), pois o BASIC da B apenas expande o da A.
 *
 * Sem argumentos abre a janela. Com argumentos, funciona em linha
 * de comando:
 *   mc1000-wav-basic.exe --wav-para-txt entrada.wav [saída.txt] [--bloco N]
 *   mc1000-wav-basic.exe --txt-para-wav entrada.txt [saída.wav]
 *                        [--nome NOME] [--rápido] [--cas]
 *   mc1000-wav-basic.exe --listar-blocos entrada.wav
 */
#ifndef UNICODE
#define UNICODE
#endif
#ifndef _UNICODE
#define _UNICODE
#endif
#define WIN32_LEAN_AND_MEAN
#include <windows.h>
#include <commdlg.h>
#include <shellapi.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <ctype.h>
#include "converter.h"

#define APP_NAME L"MC 1000 - WAV \u2194 BASIC"
#define APP_VERSION "0.01"

/* ---------------- utilidades ---------------- */

static unsigned char *read_all_w(const wchar_t *path, size_t *len) {
    HANDLE h = CreateFileW(path, GENERIC_READ, FILE_SHARE_READ, NULL,
                           OPEN_EXISTING, FILE_ATTRIBUTE_NORMAL, NULL);
    LARGE_INTEGER size;
    unsigned char *buf;
    DWORD got = 0;
    if (h == INVALID_HANDLE_VALUE) return NULL;
    if (!GetFileSizeEx(h, &size) || size.QuadPart > 512 * 1024 * 1024) {
        CloseHandle(h);
        return NULL;
    }
    buf = (unsigned char *)malloc((size_t)size.QuadPart + 1);
    if (!buf) { CloseHandle(h); return NULL; }
    if (size.QuadPart > 0 &&
        !ReadFile(h, buf, (DWORD)size.QuadPart, &got, NULL)) {
        free(buf); CloseHandle(h); return NULL;
    }
    CloseHandle(h);
    buf[got] = 0;
    *len = got;
    return buf;
}

static int write_all_w(const wchar_t *path, const void *data, size_t len) {
    HANDLE h = CreateFileW(path, GENERIC_WRITE, 0, NULL, CREATE_ALWAYS,
                           FILE_ATTRIBUTE_NORMAL, NULL);
    DWORD put = 0;
    int ok;
    if (h == INVALID_HANDLE_VALUE) return 0;
    ok = WriteFile(h, data, (DWORD)len, &put, NULL) && put == len;
    CloseHandle(h);
    return ok;
}

static int file_exists_w(const wchar_t *path) {
    DWORD a = GetFileAttributesW(path);
    return a != INVALID_FILE_ATTRIBUTES && !(a & FILE_ATTRIBUTE_DIRECTORY);
}

/* caminho com a extensão trocada (ou acrescentada) */
static void replace_ext_w(const wchar_t *path, const wchar_t *ext,
                          wchar_t *out, size_t cap) {
    const wchar_t *dot = wcsrchr(path, L'.');
    const wchar_t *slash = wcsrchr(path, L'\\');
    const wchar_t *slash2 = wcsrchr(path, L'/');
    if (slash2 > slash) slash = slash2;
    if (dot && (!slash || dot > slash))
        _snwprintf(out, cap, L"%.*s.%s", (int)(dot - path), path, ext);
    else
        _snwprintf(out, cap, L"%s.%s", path, ext);
    out[cap - 1] = 0;
}

static void narrow_to_wide(const char *s, wchar_t *out, size_t cap) {
    MultiByteToWideChar(CP_UTF8, 0, s, -1, out, (int)cap);
    out[cap - 1] = 0;
}

static void wide_to_narrow_utf8(const wchar_t *s, char *out, size_t cap) {
    WideCharToMultiByte(CP_UTF8, 0, s, -1, out, (int)cap, NULL, NULL);
    out[cap - 1] = 0;
}

/* Nome de fita sugerido a partir do nome do arquivo: maiúsculas
 * alfanumericas, até 5. */
static void suggest_tape_name(const wchar_t *path, wchar_t *out, size_t cap) {
    const wchar_t *base = wcsrchr(path, L'\\');
    const wchar_t *base2 = wcsrchr(path, L'/');
    size_t n = 0;
    if (base2 > base) base = base2;
    base = base ? base + 1 : path;
    for (; *base && *base != L'.' && n + 1 < cap && n < 5; base++) {
        wchar_t ch = *base;
        if ((ch >= L'a' && ch <= L'z') || (ch >= L'A' && ch <= L'Z') ||
            (ch >= L'0' && ch <= L'9'))
            out[n++] = (wchar_t)towupper(ch);
    }
    out[n] = 0;
    if (!n) wcscpy(out, L"PROG");
}

/* Recursos que só a ROM B tem (SD, RS-232, PS/2): procura no texto,
 * fora de aspas e de REM, para avisar que na ROM A não roda igual. */
static void detect_b_only(const char *txt, char *out, size_t cap) {
    McBuf clean;
    const char *p;
    int pr = 0, sd = 0, neg = 0;
    mc_buf_init(&clean);
    /* copia maiuscula sem strings nem resto de REM */
    {
        int in_str = 0;
        const char *s = txt;
        while (*s) {
            if (in_str) {
                if (*s == '"') in_str = 0;
                mc_buf_add_ch(&clean, ' ');
            } else if (*s == '"') {
                in_str = 1;
                mc_buf_add_ch(&clean, '"');
            } else {
                mc_buf_add_ch(&clean, toupper((unsigned char)*s));
            }
            s++;
        }
    }
    if (!clean.data) { out[0] = 0; return; }
    p = (char *)clean.data;
    if (strstr(p, "PR#3") || strstr(p, "PR# 3") ||
        strstr(p, "PR#4") || strstr(p, "PR# 4") ||
        strstr(p, "PR#5") || strstr(p, "PR# 5")) pr = 1;
    if (strstr(p, "INP(-") || strstr(p, "INP (-") ||
        strstr(p, "OUT -") || strstr(p, "OUT-")) neg = 1;
    {
        static const char *const verbs[] = { "SAVE", "LOAD", "LIST" };
        size_t v;
        for (v = 0; v < 3 && !sd; v++) {
            const char *q = p;
            size_t vl = strlen(verbs[v]);
            while ((q = strstr(q, verbs[v])) != NULL) {
                const char *r = q + vl;
                if (*r == '*') r++;
                while (*r == ' ') r++;
                if (*r == '"') { sd = 1; break; }
                /* SAVE A$ / LOAD N$ : variavel string = SD na B */
                if (v < 2 && isalpha((unsigned char)*r)) {
                    const char *t = r;
                    while (isalnum((unsigned char)*t)) t++;
                    if (*t == '$') { sd = 1; break; }
                }
                q += vl;
            }
        }
    }
    out[0] = 0;
    if (pr) strncat(out, "PR#3/PR#4/PR#5 ", cap - strlen(out) - 1);
    if (sd) strncat(out, "SAVE/LOAD de SD (aspas/expressão) ",
                    cap - strlen(out) - 1);
    if (neg) strncat(out, "INP/OUT negativos ", cap - strlen(out) - 1);
    mc_buf_free(&clean);
}

/* ---------------- conversoes (GUI e CLI) ---------------- */

static int load_blocks(const wchar_t *path, McBlocks *blocks,
                       char *err, size_t errcap) {
    size_t len;
    unsigned char *data = read_all_w(path, &len);
    int ok;
    if (!data) {
        snprintf(err, errcap, "não consegui ler o arquivo de entrada");
        return 0;
    }
    if (len >= 12 && memcmp(data, "RIFF", 4) == 0 &&
        memcmp(data + 8, "WAVE", 4) == 0)
        ok = mc_wav_to_blocks(data, len, blocks, err, errcap);
    else
        ok = mc_cas_to_blocks(data, len, blocks, err, errcap);
    free(data);
    return ok;
}

/* block_index: 0 = primeiro bloco BASIC; senão 1..n */
static int do_wav_to_txt(const wchar_t *in, const wchar_t *out,
                         int block_index, char *report, size_t reportcap) {
    char err[1024];
    McBlocks blocks;
    McBuf txt;
    McInfo info;
    size_t idx = 0, i;
    int found = 0;
    blocks.v = NULL; blocks.n = 0; blocks.cap = 0;
    mc_buf_init(&txt);
    report[0] = 0;
    if (!load_blocks(in, &blocks, err, sizeof(err))) {
        snprintf(report, reportcap, "Erro: %s", err);
        return 0;
    }
    if (block_index > 0) {
        if ((size_t)block_index > blocks.n) {
            snprintf(report, reportcap,
                     "Erro: a fita tem %lu bloco(s); não há bloco %d",
                     (unsigned long)blocks.n, block_index);
            mc_blocks_free(&blocks);
            return 0;
        }
        idx = block_index - 1;
        found = 1;
    } else {
        for (i = 0; i < blocks.n; i++)
            if (mc_block_is_basic(&blocks.v[i])) { idx = i; found = 1; break; }
        if (!found) idx = 0;
    }
    if (!mc_block_to_txt(&blocks.v[idx], &txt, &info, err, sizeof(err))) {
        char list[2048];
        size_t used = 0;
        list[0] = 0;
        for (i = 0; i < blocks.n; i++) {
            char desc[256];
            mc_block_describe(&blocks.v[i], desc, sizeof(desc));
            used += snprintf(list + used, sizeof(list) - used,
                             "\n  %lu. %s", (unsigned long)i + 1, desc);
            if (used >= sizeof(list) - 300) break;
        }
        snprintf(report, reportcap, "Erro: %s\nBlocos na fita:%s", err, list);
        mc_blocks_free(&blocks);
        mc_buf_free(&txt);
        return 0;
    }
    if (!write_all_w(out, txt.data, txt.len)) {
        snprintf(report, reportcap, "Erro: não consegui gravar o TXT de saída");
        mc_blocks_free(&blocks);
        mc_buf_free(&txt);
        return 0;
    }
    {
        char bonly[256];
        const McBlock *b = &blocks.v[idx];
        detect_b_only((char *)txt.data, bonly, sizeof(bonly));
        snprintf(report, reportcap,
                 "Convertido: bloco %lu de %lu, \"%s\", %d linhas, "
                 "%lu bytes de programa tokenizado.",
                 (unsigned long)idx + 1, (unsigned long)blocks.n,
                 b->name[0] ? b->name : "(sem nome)", info.lines,
                 (unsigned long)info.program_bytes);
        if (info.new_tokens[0])
            strncat(report, "\nComandos novos das ROMs A/B usados: ",
                    reportcap - strlen(report) - 1),
            strncat(report, info.new_tokens, reportcap - strlen(report) - 1),
            strncat(report, " (a ROM original não conhece)",
                    reportcap - strlen(report) - 1);
        if (bonly[0]) {
            strncat(report, "\nRecursos só da ROM B detectados: ",
                    reportcap - strlen(report) - 1);
            strncat(report, bonly, reportcap - strlen(report) - 1);
            strncat(report, "- na ROM A não roda igual.",
                    reportcap - strlen(report) - 1);
        }
        if (info.warnings[0]) {
            strncat(report, "\nAvisos:\n", reportcap - strlen(report) - 1);
            strncat(report, info.warnings, reportcap - strlen(report) - 1);
        }
        if (blocks.n > 1) {
            char extra[512];
            snprintf(extra, sizeof(extra),
                     "\nA fita tem %lu blocos; converti o bloco %lu. "
                     "Escolha outro na lista para converter os demais.",
                     (unsigned long)blocks.n, (unsigned long)idx + 1);
            strncat(report, extra, reportcap - strlen(report) - 1);
        }
    }
    mc_blocks_free(&blocks);
    mc_buf_free(&txt);
    return 1;
}

static int do_txt_to_wav(const wchar_t *in, const wchar_t *out,
                         const char *tape_name, int fast, int make_cas,
                         char *report, size_t reportcap) {
    char err[1024];
    size_t len;
    unsigned char *data = read_all_w(in, &len);
    McBuf cas, wav;
    McInfo info;
    mc_buf_init(&cas); mc_buf_init(&wav);
    report[0] = 0;
    if (!data) {
        snprintf(report, reportcap, "Erro: não consegui ler o TXT de entrada");
        return 0;
    }
    if (!mc_txt_to_cas((char *)data, tape_name, &cas, &info, err, sizeof(err))) {
        snprintf(report, reportcap, "Erro: %s", err);
        free(data);
        return 0;
    }
    if (!mc_cas_to_wav(cas.data, cas.len, fast, &wav, err, sizeof(err)) ||
        !write_all_w(out, wav.data, wav.len)) {
        snprintf(report, reportcap, "Erro: não consegui gravar o WAV de saída");
        free(data); mc_buf_free(&cas); mc_buf_free(&wav);
        return 0;
    }
    if (make_cas) {
        wchar_t caspath[MAX_PATH];
        replace_ext_w(out, L"cas", caspath, MAX_PATH);
        write_all_w(caspath, cas.data, cas.len);
    }
    {
        char bonly[256];
        double seconds = (wav.len > 44 ? wav.len - 44 : 0) / 44100.0;
        detect_b_only((char *)data, bonly, sizeof(bonly));
        snprintf(report, reportcap,
                 "Convertido: %d linhas, %lu bytes de programa tokenizado, "
                 "WAV de %.1f s (velocidade %s).",
                 info.lines, (unsigned long)info.program_bytes, seconds,
                 fast ? "rápida" : "normal");
        if (tape_name && tape_name[0]) {
            char tmp[256];
            snprintf(tmp, sizeof(tmp),
                     "\nPara carregar no MC-1000: monte o WAV, rebobine, "
                     "digite LOAD %s (sem aspas: na ROM B aspas seria "
                     "cartão SD), de Play e espere o OK. Depois LIST/RUN.",
                     tape_name);
            strncat(report, tmp, reportcap - strlen(report) - 1);
        } else {
            strncat(report,
                    "\nNome em branco na fita: digite só LOAD (sem nome), "
                    "de Play e espere o OK. Depois LIST/RUN.",
                    reportcap - strlen(report) - 1);
        }
        if (info.new_tokens[0]) {
            strncat(report, "\nComandos novos das ROMs A/B usados: ",
                    reportcap - strlen(report) - 1);
            strncat(report, info.new_tokens, reportcap - strlen(report) - 1);
            strncat(report, " (a ROM original não conhece)",
                    reportcap - strlen(report) - 1);
        }
        if (bonly[0]) {
            strncat(report, "\nRecursos só da ROM B detectados: ",
                    reportcap - strlen(report) - 1);
            strncat(report, bonly, reportcap - strlen(report) - 1);
            strncat(report, "- a fita carrega na ROM A, mas o programa "
                    "não roda igual nela.", reportcap - strlen(report) - 1);
        }
        if (info.warnings[0]) {
            strncat(report, "\nAvisos:\n", reportcap - strlen(report) - 1);
            strncat(report, info.warnings, reportcap - strlen(report) - 1);
        }
    }
    free(data);
    mc_buf_free(&cas); mc_buf_free(&wav);
    return 1;
}

/* ---------------- linha de comando ---------------- */

static void print_usage(void) {
    printf("MC 1000 - WAV <-> BASIC texto (ROM B/A), versão %s\n\n"
           "Uso:\n"
           "  mc1000-wav-basic.exe --wav-para-txt entrada.wav [saída.txt] [--bloco N]\n"
           "  mc1000-wav-basic.exe --txt-para-wav entrada.txt [saída.wav]\n"
           "                      [--nome NOME] [--rápido] [--cas]\n"
           "  mc1000-wav-basic.exe --listar-blocos entrada.wav\n"
           "  mc1000-wav-basic.exe            (abre a janela)\n\n"
           "WAV -> TXT: decodifica o bloco do LOAD (nome sem aspas) e grava\n"
           "a listagem BASIC tokenizada pela tabela da ROM B (= ROM A).\n"
           "Também aceita arquivo .cas. --bloco N escolhe o bloco (padrão:\n"
           "o primeiro bloco BASIC da fita).\n\n"
           "TXT -> WAV: tokeniza as linhas numeradas e gera o WAV para\n"
           "carregar com LOAD NOME (sem aspas; na ROM B, aspas e SD).\n"
           "--nome: 1-5 caracteres na fita (padrão: derivado do arquivo;\n"
           "--nome \"\" = nome em branco, carrega com LOAD sem nome).\n"
           "--rápido: WAV rápido das fitas de jogos (padrão: normal, a\n"
           "que carrega sempre). --cas: grava também o .cas ao lado.\n",
           APP_VERSION);
}

static int run_cli(int argc, wchar_t **argv) {
    char report[8192];
    wchar_t out[MAX_PATH];
    int i;
    if (argc >= 2 && (!wcscmp(argv[1], L"--ajuda") ||
                      !wcscmp(argv[1], L"--help") ||
                      !wcscmp(argv[1], L"-h") ||
                      !wcscmp(argv[1], L"/?"))) {
        print_usage();
        return 0;
    }
    if (argc >= 2 && !wcscmp(argv[1], L"--versão")) {
        printf("%s\n", APP_VERSION);
        return 0;
    }
    if (argc >= 3 && (!wcscmp(argv[1], L"--listar-blocos") ||
                      !wcscmp(argv[1], L"--list-blocks"))) {
        char err[1024];
        McBlocks blocks;
        size_t k;
        blocks.v = NULL; blocks.n = 0; blocks.cap = 0;
        if (!load_blocks(argv[2], &blocks, err, sizeof(err))) {
            printf("Erro: %s\n", err);
            return 1;
        }
        for (k = 0; k < blocks.n; k++) {
            char desc[256];
            mc_block_describe(&blocks.v[k], desc, sizeof(desc));
            printf("%lu. %s\n", (unsigned long)k + 1, desc);
        }
        mc_blocks_free(&blocks);
        return 0;
    }
    if (argc >= 3 && (!wcscmp(argv[1], L"--wav-para-txt") ||
                      !wcscmp(argv[1], L"--wav2txt"))) {
        int block = 0;
        const wchar_t *outpath = NULL;
        for (i = 3; i < argc; i++) {
            if (!wcscmp(argv[i], L"--bloco") && i + 1 < argc)
                block = _wtoi(argv[++i]);
            else if (argv[i][0] != L'-')
                outpath = argv[i];
            else { print_usage(); return 2; }
        }
        if (!outpath) {
            replace_ext_w(argv[2], L"txt", out, MAX_PATH);
            outpath = out;
        }
        if (!do_wav_to_txt(argv[2], outpath, block, report, sizeof(report))) {
            printf("%s\n", report);
            return 1;
        }
        printf("%s\n", report);
        return 0;
    }
    if (argc >= 3 && (!wcscmp(argv[1], L"--txt-para-wav") ||
                      !wcscmp(argv[1], L"--txt2wav"))) {
        int fast = 0, make_cas = 0, have_name = 0;
        char name[64] = "";
        const wchar_t *outpath = NULL;
        for (i = 3; i < argc; i++) {
            if (!wcscmp(argv[i], L"--nome") && i + 1 < argc) {
                wide_to_narrow_utf8(argv[++i], name, sizeof(name));
                have_name = 1;
            } else if (!wcscmp(argv[i], L"--rápido") ||
                       !wcscmp(argv[i], L"--fast")) {
                fast = 1;
            } else if (!wcscmp(argv[i], L"--cas")) {
                make_cas = 1;
            } else if (argv[i][0] != L'-') {
                outpath = argv[i];
            } else { print_usage(); return 2; }
        }
        if (!have_name) {
            wchar_t suggested[8];
            suggest_tape_name(argv[2], suggested, 8);
            wide_to_narrow_utf8(suggested, name, sizeof(name));
        }
        if (!outpath) {
            replace_ext_w(argv[2], L"wav", out, MAX_PATH);
            outpath = out;
        }
        if (!do_txt_to_wav(argv[2], outpath, name, fast, make_cas,
                           report, sizeof(report))) {
            printf("%s\n", report);
            return 1;
        }
        printf("%s\n", report);
        return 0;
    }
    print_usage();
    return 2;
}

/* ---------------- janela ---------------- */

enum {
    ID_WAV_IN = 101, ID_WAV_IN_BROWSE, ID_WAV_OUT, ID_WAV_OUT_BROWSE,
    ID_BLOCK_COMBO, ID_CONVERT_WAV,
    ID_TXT_IN, ID_TXT_IN_BROWSE, ID_TXT_OUT, ID_TXT_OUT_BROWSE,
    ID_TAPE_NAME, ID_SPEED, ID_MAKE_CAS, ID_CONVERT_TXT,
    ID_STATUS, ID_ABOUT
};

static HWND g_hwnd;
static HFONT g_font, g_font_bold, g_font_title;
static HBRUSH g_header_brush;
static McBlocks g_blocks;          /* blocos do WAV selecionado */
static wchar_t g_scanned_path[MAX_PATH];
static int g_scale_num = 96;       /* DPI */

static int S(int x) { return MulDiv(x, g_scale_num, 96); }

static HWND add_control(const wchar_t *cls, const wchar_t *text, DWORD style,
                        int x, int y, int w, int h, int id) {
    HWND c = CreateWindowExW(0, cls, text,
                             WS_CHILD | WS_VISIBLE | style,
                             S(x), S(y), S(w), S(h), g_hwnd,
                             (HMENU)(INT_PTR)id, GetModuleHandleW(NULL), NULL);
    SendMessageW(c, WM_SETFONT, (WPARAM)g_font, TRUE);
    return c;
}

static void set_status(const char *utf8) {
    wchar_t buf[8192];
    HWND st = GetDlgItem(g_hwnd, ID_STATUS);
    narrow_to_wide(utf8, buf, 8192);
    SetWindowTextW(st, buf);
}

static void get_text(int id, wchar_t *buf, size_t cap) {
    GetDlgItemTextW(g_hwnd, id, buf, (int)cap);
    buf[cap - 1] = 0;
}

static int browse_open(HWND owner, const wchar_t *filter, wchar_t *path,
                       size_t cap) {
    OPENFILENAMEW ofn;
    memset(&ofn, 0, sizeof(ofn));
    ofn.lStructSize = sizeof(ofn);
    ofn.hwndOwner = owner;
    ofn.lpstrFilter = filter;
    ofn.lpstrFile = path;
    ofn.nMaxFile = (DWORD)cap;
    ofn.Flags = OFN_FILEMUSTEXIST | OFN_PATHMUSTEXIST | OFN_HIDEREADONLY;
    return GetOpenFileNameW(&ofn);
}

static int browse_save(HWND owner, const wchar_t *filter,
                       const wchar_t *defext, wchar_t *path, size_t cap) {
    OPENFILENAMEW ofn;
    memset(&ofn, 0, sizeof(ofn));
    ofn.lStructSize = sizeof(ofn);
    ofn.hwndOwner = owner;
    ofn.lpstrFilter = filter;
    ofn.lpstrFile = path;
    ofn.nMaxFile = (DWORD)cap;
    ofn.lpstrDefExt = defext;
    ofn.Flags = OFN_PATHMUSTEXIST | OFN_OVERWRITEPROMPT | OFN_HIDEREADONLY;
    return GetSaveFileNameW(&ofn);
}

/* Varre o WAV/CAS e enche a lista de blocos. */
static void scan_blocks(const wchar_t *path) {
    char err[1024];
    HWND combo = GetDlgItem(g_hwnd, ID_BLOCK_COMBO);
    size_t i;
    int first_basic = 0;
    SendMessageW(combo, CB_RESETCONTENT, 0, 0);
    mc_blocks_free(&g_blocks);
    g_scanned_path[0] = 0;
    if (!path[0]) return;
    if (!load_blocks(path, &g_blocks, err, sizeof(err))) {
        char report[1200];
        snprintf(report, sizeof(report), "Erro ao ler a fita: %s", err);
        set_status(report);
        return;
    }
    wcsncpy(g_scanned_path, path, MAX_PATH - 1);
    for (i = 0; i < g_blocks.n; i++) {
        char desc[256];
        wchar_t wdesc[256];
        mc_block_describe(&g_blocks.v[i], desc, sizeof(desc));
        narrow_to_wide(desc, wdesc, 256);
        SendMessageW(combo, CB_ADDSTRING, 0, (LPARAM)wdesc);
        if (!first_basic && mc_block_is_basic(&g_blocks.v[i]))
            first_basic = (int)i + 1;
    }
    SendMessageW(combo, CB_SETCURSEL, first_basic ? first_basic - 1 : 0, 0);
    {
        char report[512];
        snprintf(report, sizeof(report),
                 "Fita lida: %lu bloco(s). Escolha o bloco e converta "
                 "para TXT.", (unsigned long)g_blocks.n);
        set_status(report);
    }
}

static void on_wav_chosen(const wchar_t *path) {
    wchar_t out[MAX_PATH];
    SetDlgItemTextW(g_hwnd, ID_WAV_IN, path);
    replace_ext_w(path, L"txt", out, MAX_PATH);
    SetDlgItemTextW(g_hwnd, ID_WAV_OUT, out);
    scan_blocks(path);
}

static void on_txt_chosen(const wchar_t *path) {
    wchar_t out[MAX_PATH], name[8];
    SetDlgItemTextW(g_hwnd, ID_TXT_IN, path);
    replace_ext_w(path, L"wav", out, MAX_PATH);
    SetDlgItemTextW(g_hwnd, ID_TXT_OUT, out);
    suggest_tape_name(path, name, 8);
    SetDlgItemTextW(g_hwnd, ID_TAPE_NAME, name);
}

static int confirm_overwrite(const wchar_t *path) {
    wchar_t msg[MAX_PATH + 128];
    if (!file_exists_w(path)) return 1;
    _snwprintf(msg, MAX_PATH + 128,
               L"O arquivo de saída já existe:\n%s\n\nSubstituir?", path);
    return MessageBoxW(g_hwnd, msg, APP_NAME,
                       MB_YESNO | MB_ICONQUESTION) == IDYES;
}

static void on_convert_wav(void) {
    wchar_t in[MAX_PATH], out[MAX_PATH];
    char report[8192];
    int sel;
    get_text(ID_WAV_IN, in, MAX_PATH);
    get_text(ID_WAV_OUT, out, MAX_PATH);
    if (!in[0] || !out[0]) {
        set_status("Escolha o WAV de entrada e o TXT de saída.");
        return;
    }
    if (wcscmp(in, g_scanned_path) != 0) scan_blocks(in);
    sel = (int)SendDlgItemMessageW(g_hwnd, ID_BLOCK_COMBO, CB_GETCURSEL, 0, 0);
    if (!confirm_overwrite(out)) return;
    if (do_wav_to_txt(in, out, sel >= 0 ? sel + 1 : 0,
                      report, sizeof(report))) {
        set_status(report);
    } else {
        set_status(report);
        MessageBoxW(g_hwnd, L"A conversão não deu certo. "
                    L"Veja o detalhe no quadro de mensagens.",
                    APP_NAME, MB_OK | MB_ICONERROR);
    }
}

static void on_convert_txt(void) {
    wchar_t in[MAX_PATH], out[MAX_PATH], wname[16];
    char name[64], report[8192];
    int fast, make_cas;
    get_text(ID_TXT_IN, in, MAX_PATH);
    get_text(ID_TXT_OUT, out, MAX_PATH);
    get_text(ID_TAPE_NAME, wname, 16);
    wide_to_narrow_utf8(wname, name, sizeof(name));
    if (!in[0] || !out[0]) {
        set_status("Escolha o TXT de entrada e o WAV de saída.");
        return;
    }
    fast = (int)SendDlgItemMessageW(g_hwnd, ID_SPEED, CB_GETCURSEL, 0, 0) == 1;
    make_cas = IsDlgButtonChecked(g_hwnd, ID_MAKE_CAS) == BST_CHECKED;
    if (!confirm_overwrite(out)) return;
    if (do_txt_to_wav(in, out, name, fast, make_cas,
                      report, sizeof(report))) {
        set_status(report);
    } else {
        set_status(report);
        MessageBoxW(g_hwnd, L"A conversão não deu certo. "
                    L"Veja o detalhe no quadro de mensagens.",
                    APP_NAME, MB_OK | MB_ICONERROR);
    }
}

static LRESULT CALLBACK wnd_proc(HWND hwnd, UINT msg, WPARAM wp, LPARAM lp) {
    switch (msg) {
    case WM_COMMAND: {
        int id = LOWORD(wp);
        wchar_t path[MAX_PATH];
        switch (id) {
        case ID_WAV_IN_BROWSE:
            get_text(ID_WAV_IN, path, MAX_PATH);
            if (browse_open(hwnd,
                    L"Fita do MC-1000 (*.wav;*.cas)\0*.wav;*.cas\0"
                    L"Todos os arquivos (*.*)\0*.*\0", path, MAX_PATH))
                on_wav_chosen(path);
            break;
        case ID_WAV_OUT_BROWSE:
            get_text(ID_WAV_OUT, path, MAX_PATH);
            if (browse_save(hwnd, L"Texto BASIC (*.txt)\0*.txt\0", L"txt",
                            path, MAX_PATH))
                SetDlgItemTextW(hwnd, ID_WAV_OUT, path);
            break;
        case ID_TXT_IN_BROWSE:
            get_text(ID_TXT_IN, path, MAX_PATH);
            if (browse_open(hwnd,
                    L"Texto BASIC (*.txt;*.bas)\0*.txt;*.bas\0"
                    L"Todos os arquivos (*.*)\0*.*\0", path, MAX_PATH))
                on_txt_chosen(path);
            break;
        case ID_TXT_OUT_BROWSE:
            get_text(ID_TXT_OUT, path, MAX_PATH);
            if (browse_save(hwnd, L"Fita WAV (*.wav)\0*.wav\0", L"wav",
                            path, MAX_PATH))
                SetDlgItemTextW(hwnd, ID_TXT_OUT, path);
            break;
        case ID_CONVERT_WAV: on_convert_wav(); break;
        case ID_CONVERT_TXT: on_convert_txt(); break;
        case ID_ABOUT:
            MessageBoxW(hwnd,
                L"MC 1000 - WAV \u2194 BASIC texto, versão " L"0.01" L"\n\n"
                L"Converte o programa BASIC de fita (bloco do LOAD, nome "
                L"sem aspas) de WAV para listagem em TXT e de volta.\n\n"
                L"A tokenização e a da ROM MC-1000B, que e a mesma da "
                L"MC-1000A: 96 palavras originais + CIRCLE, BEEP, NOBEEP, "
                L"GR6, COLOR2, HGR2, CLEAR2 e TSAVE. O BASIC da B apenas "
                L"expande o da A (SD, RS-232, PS/2), sem mudar tokens nem "
                L"o formato de fita.\n\n"
                L"Arraste um .wav/.cas ou um .txt/.bas para a janela.",
                APP_NAME, MB_OK | MB_ICONINFORMATION);
            break;
        }
        return 0;
    }
    case WM_DROPFILES: {
        HDROP drop = (HDROP)wp;
        UINT count = DragQueryFileW(drop, 0xFFFFFFFF, NULL, 0), i;
        for (i = 0; i < count; i++) {
            wchar_t path[MAX_PATH];
            const wchar_t *ext;
            DragQueryFileW(drop, i, path, MAX_PATH);
            ext = wcsrchr(path, L'.');
            if (ext && (!_wcsicmp(ext, L".wav") || !_wcsicmp(ext, L".cas")))
                on_wav_chosen(path);
            else if (ext && (!_wcsicmp(ext, L".txt") || !_wcsicmp(ext, L".bas")))
                on_txt_chosen(path);
        }
        DragFinish(drop);
        return 0;
    }
    case WM_CTLCOLORSTATIC: {
        int id = GetDlgCtrlID((HWND)lp);
        if (id == 900 || id == 901) {
            SetBkMode((HDC)wp, TRANSPARENT);
            SetTextColor((HDC)wp, RGB(255, 255, 255));
            return (LRESULT)g_header_brush;
        }
        break;
    }
    case WM_DESTROY:
        PostQuitMessage(0);
        return 0;
    }
    return DefWindowProcW(hwnd, msg, wp, lp);
}

static void build_window(void) {
    HWND c;
    /* cabeçalho */
    c = add_control(L"STATIC", L"", SS_LEFT, 0, 0, 780, 58, 900);
    (void)c;
    c = add_control(L"STATIC",
                    L"MC 1000  \u2014  WAV \u2194 BASIC texto",
                    SS_LEFT, 16, 6, 560, 28, 901);
    SendMessageW(c, WM_SETFONT, (WPARAM)g_font_title, TRUE);
    c = add_control(L"STATIC",
                    L"Programa do LOAD (fita, nome sem aspas) \u00b7 "
                    L"tokens da ROM B = ROM A",
                    SS_LEFT, 16, 34, 560, 20, 901);
    add_control(L"BUTTON", L"Sobre", BS_PUSHBUTTON, 700, 14, 64, 28, ID_ABOUT);

    /* WAV -> TXT */
    add_control(L"BUTTON", L" WAV \u2192 TXT  (listagem do programa da fita) ",
                BS_GROUPBOX, 12, 68, 756, 150, -1);
    add_control(L"STATIC", L"WAV/CAS de entrada:", SS_LEFT, 24, 92, 140, 20, -1);
    add_control(L"EDIT", L"", WS_BORDER | ES_AUTOHSCROLL, 24, 112, 620, 26,
                ID_WAV_IN);
    add_control(L"BUTTON", L"Procurar...", BS_PUSHBUTTON, 652, 112, 104, 26,
                ID_WAV_IN_BROWSE);
    add_control(L"STATIC", L"Bloco da fita:", SS_LEFT, 24, 146, 140, 20, -1);
    add_control(L"COMBOBOX", L"", CBS_DROPDOWNLIST | WS_VSCROLL,
                24, 166, 360, 120, ID_BLOCK_COMBO);
    add_control(L"STATIC", L"TXT de saída:", SS_LEFT, 400, 146, 140, 20, -1);
    add_control(L"EDIT", L"", WS_BORDER | ES_AUTOHSCROLL, 400, 166, 244, 26,
                ID_WAV_OUT);
    add_control(L"BUTTON", L"Procurar...", BS_PUSHBUTTON, 652, 166, 104, 26,
                ID_WAV_OUT_BROWSE);
    c = add_control(L"BUTTON", L"Converter WAV para TXT",
                    BS_DEFPUSHBUTTON, 24, 198, 220, 30, ID_CONVERT_WAV);
    SendMessageW(c, WM_SETFONT, (WPARAM)g_font_bold, TRUE);

    /* TXT -> WAV */
    add_control(L"BUTTON", L" TXT \u2192 WAV  (fita para carregar com LOAD) ",
                BS_GROUPBOX, 12, 230, 756, 182, -1);
    add_control(L"STATIC", L"TXT de entrada (linhas numeradas):",
                SS_LEFT, 24, 254, 300, 20, -1);
    add_control(L"EDIT", L"", WS_BORDER | ES_AUTOHSCROLL, 24, 274, 620, 26,
                ID_TXT_IN);
    add_control(L"BUTTON", L"Procurar...", BS_PUSHBUTTON, 652, 274, 104, 26,
                ID_TXT_IN_BROWSE);
    add_control(L"STATIC", L"WAV de saída:", SS_LEFT, 24, 308, 140, 20, -1);
    add_control(L"EDIT", L"", WS_BORDER | ES_AUTOHSCROLL, 24, 328, 400, 26,
                ID_TXT_OUT);
    add_control(L"BUTTON", L"Procurar...", BS_PUSHBUTTON, 432, 328, 104, 26,
                ID_TXT_OUT_BROWSE);
    add_control(L"STATIC", L"Nome na fita (1-5):", SS_LEFT, 552, 308, 140, 20,
                -1);
    c = add_control(L"EDIT", L"", WS_BORDER | ES_UPPERCASE, 552, 328, 80, 26,
                    ID_TAPE_NAME);
    SendMessageW(c, EM_LIMITTEXT, 5, 0);
    add_control(L"STATIC", L"Velocidade:", SS_LEFT, 24, 362, 90, 20, -1);
    c = add_control(L"COMBOBOX", L"", CBS_DROPDOWNLIST | WS_VSCROLL,
                    112, 360, 300, 90, ID_SPEED);
    SendMessageW(c, CB_ADDSTRING, 0,
                 (LPARAM)L"Normal (carrega sempre nas ROMs A e B)");
    SendMessageW(c, CB_ADDSTRING, 0,
                 (LPARAM)L"Rápida (formato das fitas de jogos)");
    SendMessageW(c, CB_SETCURSEL, 0, 0);
    add_control(L"BUTTON", L"Gravar também o .cas ao lado do WAV",
                BS_AUTOCHECKBOX, 432, 362, 300, 22, ID_MAKE_CAS);
    c = add_control(L"BUTTON", L"Converter TXT para WAV",
                    BS_DEFPUSHBUTTON, 24, 388, 220, 30, ID_CONVERT_TXT);
    SendMessageW(c, WM_SETFONT, (WPARAM)g_font_bold, TRUE);
    add_control(L"STATIC",
                L"Nome em branco = carrega com LOAD sem nome.",
                SS_LEFT, 256, 394, 400, 20, -1);

    /* mensagens */
    add_control(L"STATIC", L"Mensagens:", SS_LEFT, 12, 424, 140, 20, -1);
    add_control(L"EDIT",
                L"Escolha um WAV para listar o programa, ou um TXT para "
                L"gerar a fita. Também pode arrastar o arquivo para cá.",
                WS_BORDER | ES_MULTILINE | ES_READONLY | WS_VSCROLL,
                12, 446, 756, 118, ID_STATUS);
}

int WINAPI wWinMain(HINSTANCE inst, HINSTANCE prev, LPWSTR cmdline, int show) {
    int argc = 0;
    wchar_t **argv = CommandLineToArgvW(GetCommandLineW(), &argc);
    WNDCLASSW wc;
    MSG msg;
    HDC dc;
    (void)prev; (void)cmdline;

    /* linha de comando: qualquer opção --... não abre a janela */
    if (argc >= 2 && argv[1][0] == L'-') {
        int rc;
        if (AttachConsole(ATTACH_PARENT_PROCESS)) {
            FILE *f;
            freopen_s(&f, "CONOUT$", "w", stdout);
            freopen_s(&f, "CONOUT$", "w", stderr);
            SetConsoleOutputCP(CP_UTF8);
        }
        rc = run_cli(argc, argv);
        fflush(stdout);
        return rc;
    }

    dc = GetDC(NULL);
    g_scale_num = GetDeviceCaps(dc, LOGPIXELSX);
    ReleaseDC(NULL, dc);
    if (g_scale_num < 72) g_scale_num = 96;

    g_font = CreateFontW(-S(13), 0, 0, 0, FW_NORMAL, FALSE, FALSE, FALSE,
                         DEFAULT_CHARSET, OUT_DEFAULT_PRECIS,
                         CLIP_DEFAULT_PRECIS, CLEARTYPE_QUALITY,
                         DEFAULT_PITCH, L"Segoe UI");
    g_font_bold = CreateFontW(-S(13), 0, 0, 0, FW_BOLD, FALSE, FALSE, FALSE,
                              DEFAULT_CHARSET, OUT_DEFAULT_PRECIS,
                              CLIP_DEFAULT_PRECIS, CLEARTYPE_QUALITY,
                              DEFAULT_PITCH, L"Segoe UI");
    g_font_title = CreateFontW(-S(21), 0, 0, 0, FW_BOLD, FALSE, FALSE, FALSE,
                               DEFAULT_CHARSET, OUT_DEFAULT_PRECIS,
                               CLIP_DEFAULT_PRECIS, CLEARTYPE_QUALITY,
                               DEFAULT_PITCH, L"Segoe UI");
    g_header_brush = CreateSolidBrush(RGB(0, 84, 48));

    memset(&wc, 0, sizeof(wc));
    wc.lpfnWndProc = wnd_proc;
    wc.hInstance = inst;
    wc.hCursor = LoadCursorW(NULL, IDC_ARROW);
    wc.hbrBackground = (HBRUSH)(COLOR_BTNFACE + 1);
    wc.lpszClassName = L"MC1000WavBasic";
    wc.hIcon = LoadIconW(inst, MAKEINTRESOURCEW(1));
    RegisterClassW(&wc);

    g_hwnd = CreateWindowExW(0, L"MC1000WavBasic", APP_NAME,
                             WS_OVERLAPPED | WS_CAPTION | WS_SYSMENU |
                             WS_MINIMIZEBOX,
                             CW_USEDEFAULT, CW_USEDEFAULT,
                             S(792), S(612), NULL, NULL, inst, NULL);
    if (!g_hwnd) return 1;
    build_window();
    DragAcceptFiles(g_hwnd, TRUE);
    ShowWindow(g_hwnd, show);
    UpdateWindow(g_hwnd);

    /* arquivo passado na linha de comando preenche o formulário */
    if (argc >= 2) {
        const wchar_t *ext = wcsrchr(argv[1], L'.');
        if (ext && (!_wcsicmp(ext, L".wav") || !_wcsicmp(ext, L".cas")))
            on_wav_chosen(argv[1]);
        else if (ext && (!_wcsicmp(ext, L".txt") || !_wcsicmp(ext, L".bas")))
            on_txt_chosen(argv[1]);
    }

    while (GetMessageW(&msg, NULL, 0, 0) > 0) {
        if (!IsDialogMessageW(g_hwnd, &msg)) {
            TranslateMessage(&msg);
            DispatchMessageW(&msg);
        }
    }
    mc_blocks_free(&g_blocks);
    return (int)msg.wParam;
}
