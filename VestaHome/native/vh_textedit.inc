// VestaHome, part of home.cpp (included by it, in order; one translation unit).
// The text files' editor (2026-10-22, the user: Notepad's CE keyboard keeps vanishing): our keyboard, a line at a
// time - the configs (the widgets' .ini, apps.txt, radio.txt) are lines; "key=value" opens its value only. The
// document (its lines, read and written back as it was) is textdoc.cpp; here its screen: the list, the keyboard, the
// dock. Opened from "Diagnostics -> Text files" (the file chooser, .ini / .txt / .cfg) and from the home's widgets
// list (a user widget's .ini; saved - the widgets read again).

static TextDoc  s_te;
static wchar_t  s_teFile[MAX_PATH];
static int      s_teSel = -1, s_teAt = -1;   // s_teAt: the line on the keyboard (-1 none)
static bool     s_teDirty, s_teDelArm, s_teQuitArm, s_teNew, s_teWidget;
static wchar_t  s_teBuf[kTdLen];      // what the keyboard edits: the line, or its value
static wchar_t  s_teTitle[96];        // the keyboard's title: the key, "СТРОКА N", "НОВАЯ СТРОКА"
static Screen   s_teBack = S_HOME;

static Scroll s_teList = { 0, 0, 46 * 3 };   // the lines: the finger scrolls them, the dock stays

static void TeShow(int i)   // line i in sight
{
    int top = i * 46, h = s_teList.view.bottom - s_teList.view.top;
    if (h <= 0)
        h = 322;
    if (top < s_teList.pos)
        s_teList.pos = top;
    else if (top + 46 > s_teList.pos + h)
        s_teList.pos = top + 46 - h;
}

static bool TeOpen(const wchar_t* path, Screen back, bool widget)
{
    TdFree(&s_te);
    wcsncpy(s_teFile, path, MAX_PATH - 1);
    s_teFile[MAX_PATH - 1] = 0;
    s_teBack = back;
    s_teWidget = widget;
    s_teSel = -1;
    s_teList.pos = 0;
    s_teDirty = s_teDelArm = s_teQuitArm = false;
    DWORD size = 0;
    char* buf = ReadAll(path, &size);
    s_screen = S_TEXTEDIT;
    if (!buf) {
        wcscpy(s_status, GetFileAttributes(path) == 0xFFFFFFFF ? L"новый файл" : L"файл не читается");
        return false;
    }
    TdRead r = TdParse(&s_te, buf);
    wcscpy(s_status, r == TD_LONG ? L"файл длиннее 500 строк: только просмотр"
                     : r == TD_CUT ? L"длинные строки обрезаны: только просмотр" : L"");
    free(buf);
    return true;
}

static bool TeReadOnly()   // a file read only in part must not be written back
{
    return s_te.ro;
}

static void TeSave()
{
    if (TeReadOnly())
        return;
    if (!TdSave(&s_te, s_teFile)) {
        wcscpy(s_status, L"не удалось записать");
        return;
    }
    s_teDirty = false;
    wcscpy(s_status, L"сохранено (прежний — .bak)");
    VLog(L"редактор: сохранён %s, строк %d", s_teFile, s_te.count);
    if (s_teWidget)
        UserWidgetsScan();
}

// A line onto the keyboard: its value when it is key=value, else all of it; new: an empty line after the selected
static void TeEdit(int i, bool isNew)
{
    s_teNew = isNew;
    s_teAt = i;
    s_teBuf[0] = 0;
    if (isNew) {
        wcscpy(s_teTitle, L"Новая строка");
    } else {
        int k = TdKeyLen(s_te.line[i]);
        if (k)
            _snwprintf(s_teTitle, 96, L"%.*s =", k < 80 ? k : 80, s_te.line[i]);
        else
            _snwprintf(s_teTitle, 96, L"СТРОКА %d", i + 1);
        s_teTitle[95] = 0;
        TdPart(&s_te, i, s_teBuf, kTdLen);
    }
    OpenKeysFor(s_teBuf, kTdLen - 1, s_teTitle, S_TEXTEDIT);
}

static void TeKeysDone()   // (CfgKeysDone): the keyboard's text back into its line
{
    int i = s_teAt;
    s_teAt = -1;
    if (i < 0)
        return;
    if (s_teNew ? !s_teBuf[0] || !TdInsert(&s_te, i, s_teBuf) : !TdPutPart(&s_te, i, s_teBuf))
        return;
    s_teSel = i;
    TeShow(i);
    s_teDirty = true;
    s_status[0] = 0;
    s_teQuitArm = false;
}

static void TeDelete()
{
    if (s_teSel < 0 || s_teSel >= s_te.count)
        return;
    TdDelete(&s_te, s_teSel);
    if (s_teSel >= s_te.count)
        s_teSel = s_te.count - 1;
    s_teDirty = true;
    s_teDelArm = false;
}

static void TeClose()
{
    TdFree(&s_te);
    s_teFile[0] = 0;
    s_status[0] = 0;
    s_screen = s_teBack;
}

// The file's lines in a list the finger scrolls (the dock stays): the number, key=value in two parts, comments
// dim; a tap selects, the selected one tapped again goes to the keyboard. The dock: back (asks when changed), add,
// delete (asks), save.
static void ScrTextEdit(HDC dc)
{
    const wchar_t* fn = wcsrchr(s_teFile, L'\\');
    wchar_t s[MAX_PATH + 32];
    _snwprintf(s, MAX_PATH + 32, L"Текст · %s%s", fn ? fn + 1 : s_teFile, s_teDirty ? L" *" : L"");
    s[MAX_PATH + 31] = 0;
    Frame(dc, s, A_TEBACK);
    Panel(dc, 16, 64, 768, 330);
    s_teList.content = s_te.count * 46;
    ScrollBegin(dc, s_teList, 16, 68, 736, 390);
    int first = s_teList.pos / 46;
    for (int i = first; i < s_te.count; i++) {   // only the lines in sight
        int y = 68 + i * 46 - s_teList.pos;
        if (y >= 390)
            break;
        bool sel = i == s_teSel, d = Zone(16, y, 720, 46, A_TELINE, i);
        if (sel || d)
            R(dc, 20, y + 2, 712, 42, 8, d ? kOrange : kPanel2, d ? CLR_INVALID : kOrange);
        else if (i)
            Sep(dc, 32, y, 692);
        COLORREF fg = d ? kInk : kText, mg = d ? kInk : kMuted;
        wchar_t no[8];
        _snwprintf(no, 8, L"%d", i + 1);
        T(dc, 64, y + 29, no, 13, d ? kInk : kDim, 400, AL_END);
        const wchar_t* line = s_te.line[i];
        int k = TdKeyLen(line);
        if (k) {
            wchar_t key[96];
            _snwprintf(key, 96, L"%.*s", k < 95 ? k : 95, line);
            key[95] = 0;
            T(dc, 80, y + 29, key, 16, mg, 400, AL_START, 230);
            T(dc, 320, y + 29, line + k + 1, 17, fg, 700, AL_START, 404);
        } else {
            bool note = line[0] == L'#' || line[0] == L';';
            T(dc, 80, y + 29, line[0] ? line : L"(пустая)", 16, d ? kInk : note || !line[0] ? kDim : kText,
              line[0] == L'[' ? 700 : 400, AL_START, 644);
        }
    }
    ScrollEnd(dc, s_teList, 740, 68, 40, 322, 60);
    if (!s_te.count)
        EmptyList(dc, 40, 110, 680, L"Файл пуст", L"«+ Строка» добавит первую");
    Dock(dc);
    bool ro = TeReadOnly();
    Button(dc, 88, 410, 168, 58, L"+ Строка", ro || s_te.count >= kTdMax ? B_DIS : B_N, IC_NONE, 17, 0,   // (right of
           ro ? A_NONE : A_TEADD);                                                                         //  "back")
    bool can = s_teSel >= 0 && !ro;
    Button(dc, 264, 410, 168, 58, s_teDelArm ? L"Точно удалить?" : L"Удалить", !can ? B_DIS : s_teDelArm ? B_FILL : B_N,
           IC_NONE, 17, 0, can ? A_TEDEL : A_NONE);
    Button(dc, 440, 410, 168, 58, L"Изменить", can ? B_N : B_DIS, IC_NONE, 17, 0, can ? A_TELINE : A_NONE, s_teSel);
    Button(dc, 616, 410, 168, 58, L"Сохранить", s_teDirty && !ro ? B_PRI : B_DIS, IC_NONE, 17, 0,
           s_teDirty && !ro ? A_TESAVE : A_NONE);
}

// The actions (DoAction): a line tapped, add, delete, save, back
static void TeAction(Action a, int arg)
{
    if (a != A_TEDEL)
        s_teDelArm = false;
    if (a != A_TEBACK)
        s_teQuitArm = false;
    switch (a) {
    case A_TELINE:
        if (arg == s_teSel && !TeReadOnly())
            TeEdit(arg, false);
        else
            s_teSel = arg;
        break;
    case A_TEADD:
        TeEdit(s_teSel >= 0 ? s_teSel + 1 : s_te.count, true);
        break;
    case A_TEDEL:
        if (s_teDelArm)
            TeDelete();
        else
            s_teDelArm = true;
        break;
    case A_TESAVE:
        TeSave();
        break;
    case A_TEBACK:
        if (s_teDirty && !s_teQuitArm) {   // (the frame shows the status)
            s_teQuitArm = true;
            wcscpy(s_status, L"не сохранено, нажмите «Назад» ещё раз");
        } else
            TeClose();
        break;
    default:
        break;
    }
}
