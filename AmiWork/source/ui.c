#include "ui.h"

#include <stdio.h>
#include <string.h>

#include <proto/exec.h>
#include <proto/dos.h>
#include <proto/intuition.h>
#include <proto/graphics.h>
#include <intuition/intuition.h>
#include <intuition/screens.h>
#include <graphics/displayinfo.h>
#include <graphics/text.h>
#include <libraries/gadtools.h>

#include "editor.h"
#include "github.h"
#include "http.h"
#include "checkout.h"
#include "build.h"

#define UI_WIDTH 640
#define UI_HEIGHT 256
#define UI_EDITOR_TOP 82
#define UI_EDITOR_LINES 20
#define UI_COLUMNS 80

struct IntuitionBase *IntuitionBase = NULL;
struct GfxBase *GfxBase = NULL;

typedef struct {
    Editor editor;
    Checkout checkout;
    int checkout_active;
    char repository[256];
    char destination[512];
    char filename[1024];
    char project[1024];
    char status[512];
    BuildLanguage language;
    size_t column_scroll;
    int focus;
    int rtg;
    struct Screen *screen;
    struct Window *window;
    struct TextFont *font;
    struct TextAttr font_attr;
} Ui;

static void ui_message(Ui *ui, const char *message)
{
    snprintf(ui->status, sizeof(ui->status), "%s", message);
}

static void ui_text(Ui *ui, int x, int y, const char *text, int pen)
{
    struct RastPort *port = ui->window->RPort;
    size_t length = strlen(text);

    SetAPen(port, pen);
    SetBPen(port, 0);
    Move(port, x, y);
    Text(port, (CONST_STRPTR)text, (UWORD)(length > 65535U ? 65535U : length));
}

static void ui_field(Ui *ui, int index, int y, const char *label,
                     const char *value)
{
    char visible[UI_COLUMNS];
    size_t length = strlen(value);
    size_t start = length > 72U ? length - 72U : 0;
    struct RastPort *port = ui->window->RPort;

    ui_text(ui, 2, y + 7, label, 1);
    SetAPen(port, ui->focus == index ? 2 : 1);
    RectFill(port, 48, y, 638, y + 9);
    SetAPen(port, 0);
    RectFill(port, 49, y + 1, 637, y + 8);
    snprintf(visible, sizeof(visible), "%s", value + start);
    ui_text(ui, 51, y + 7, visible, 1);
}

static void ui_button(Ui *ui, int index, const char *label, int active)
{
    struct RastPort *port = ui->window->RPort;
    int x = index * 80;

    SetAPen(port, active ? 2 : 1);
    RectFill(port, x + 1, 62, x + 77, 77);
    SetAPen(port, 0);
    RectFill(port, x + 2, 63, x + 76, 76);
    ui_text(ui, x + 5, 73, label, active ? 2 : 1);
}

static void ui_cursor_visible(Ui *ui)
{
    size_t line, column;

    ed_position(&ui->editor, ui->editor.cursor, &line, &column);
    if (line < ui->editor.scroll)
        ui->editor.scroll = line;
    else if (line >= ui->editor.scroll + UI_EDITOR_LINES)
        ui->editor.scroll = line - UI_EDITOR_LINES + 1U;
    if (column < ui->column_scroll)
        ui->column_scroll = column;
    else if (column >= ui->column_scroll + UI_COLUMNS)
        ui->column_scroll = column - UI_COLUMNS + 1U;
}

static void ui_editor(Ui *ui)
{
    struct RastPort *port = ui->window->RPort;
    size_t line_offset = ed_offset(&ui->editor, ui->editor.scroll, 0);
    size_t cursor_line, cursor_column;
    int row;

    ed_position(&ui->editor, ui->editor.cursor, &cursor_line, &cursor_column);
    SetAPen(port, 0);
    RectFill(port, 0, UI_EDITOR_TOP, 639, 242);
    for (row = 0; row < UI_EDITOR_LINES; ++row) {
        char line[UI_COLUMNS + 1];
        size_t start = line_offset;
        size_t end;
        size_t visible_start;
        size_t count = 0;
        size_t i;
        int y = UI_EDITOR_TOP + row * 8;

        end = start;
        while (end < ui->editor.length && ui->editor.data[end] != '\n')
            ++end;
        visible_start = start + ui->column_scroll;
        if (visible_start > end)
            visible_start = end;
        for (i = visible_start; i < end && count < UI_COLUMNS; ++i) {
            unsigned char ch = (unsigned char)ui->editor.data[i];
            line[count++] = ch >= 32 && ch < 127 ? (char)ch : '.';
        }
        line[count] = '\0';
        if (count)
            ui_text(ui, 1, y + 7, line, 1);
        if (ui->focus == 0 && cursor_line == ui->editor.scroll + (size_t)row &&
            cursor_column >= ui->column_scroll &&
            cursor_column < ui->column_scroll + UI_COLUMNS) {
            int x = 1 + (int)(cursor_column - ui->column_scroll) * 8;
            char cursor_text[2];
            size_t cursor = ui->editor.cursor;
            cursor_text[0] = cursor < ui->editor.length &&
                             ui->editor.data[cursor] != '\n' &&
                             (unsigned char)ui->editor.data[cursor] >= 32 &&
                             (unsigned char)ui->editor.data[cursor] < 127
                                 ? ui->editor.data[cursor] : ' ';
            cursor_text[1] = '\0';
            SetAPen(port, 2);
            RectFill(port, x, y, x + 7, y + 7);
            ui_text(ui, x, y + 7, cursor_text, 0);
        }
        if (end >= ui->editor.length)
            break;
        line_offset = end + 1U;
    }
}

static void ui_draw(Ui *ui)
{
    char label[32];
    char title[100];
    struct RastPort *port = ui->window->RPort;

    SetDrMd(port, JAM2);
    SetFont(port, ui->font);
    SetAPen(port, 0);
    RectFill(port, 0, 0, 639, 255);
    snprintf(title, sizeof(title), "AmiWork 1.0.0 - %s - 68040+/FPU/MMU",
             ui->rtg ? "RTG public screen" : "AGA PAL HiRes");
    ui_text(ui, 2, 8, title, 1);
    ui_field(ui, 1, 12, "Repo:", ui->repository);
    ui_field(ui, 2, 24, "Dest:", ui->destination);
    ui_field(ui, 3, 36, "File:", ui->filename);
    ui_field(ui, 4, 48, "Make:", ui->project);
    ui_button(ui, 0, ui->checkout_active ? "Cancel" : "Checkout", ui->checkout_active);
    ui_button(ui, 1, "Open", 0);
    ui_button(ui, 2, "Save", 0);
    snprintf(label, sizeof(label), "%s", build_language_name(ui->language));
    ui_button(ui, 3, label, 1);
    ui_button(ui, 4, "Build", 0);
    ui_button(ui, 5, "Make", 0);
    ui_button(ui, 6, ui->rtg ? "AGA" : "RTG", 0);
    ui_button(ui, 7, "Quit", 0);
    ui_cursor_visible(ui);
    ui_editor(ui);
    SetAPen(port, 0);
    RectFill(port, 0, 244, 639, 255);
    ui_text(ui, 2, 252, ui->status, 3);
}

static void ui_project_from_file(Ui *ui)
{
    const char *slash = strrchr(ui->filename, '/');
    const char *colon = strrchr(ui->filename, ':');
    const char *end = slash;
    size_t length;

    if (!end || (colon && colon > end))
        end = colon;
    if (!end) {
        ui->project[0] = '\0';
        return;
    }
    length = (size_t)(end - ui->filename) + 1U;
    if (length >= sizeof(ui->project))
        return;
    memcpy(ui->project, ui->filename, length);
    ui->project[length] = '\0';
}

static int ui_checkout(Ui *ui)
{
    if (!checkout_start(&ui->checkout, ui->repository, ui->destination)) {
        ui_message(ui, ui->checkout.error);
        checkout_free(&ui->checkout);
        return 0;
    }
    ui->checkout_active = 1;
    ui_message(ui, "Checkout started; select Cancel to stop it.");
    return 1;
}

static void ui_checkout_cancel(Ui *ui)
{
    checkout_cancel(&ui->checkout);
    checkout_free(&ui->checkout);
    ui->checkout_active = 0;
    ui_message(ui, "Checkout cancelled; editor contents preserved.");
}

static void ui_checkout_poll(Ui *ui)
{
    CheckoutState state = checkout_poll(&ui->checkout);
    if (state == CHECKOUT_DOWNLOAD) {
        snprintf(ui->status, sizeof(ui->status), "Downloading verified HTTPS snapshot: %lu bytes.",
                 ui->checkout.bytes_done);
    } else if (state == CHECKOUT_EXTRACT) {
        snprintf(ui->status, sizeof(ui->status), "Extracting ZIP: %lu/%lu entries.",
                 ui->checkout.entries_done, ui->checkout.entries_total);
    } else if (state == CHECKOUT_DONE) {
        snprintf(ui->project, sizeof(ui->project), "%s/%s",
                 ui->destination, ui->checkout.result.root);
        snprintf(ui->status, sizeof(ui->status), "Checked out %lu files into %.460s.",
                 ui->checkout.result.files, ui->project);
        checkout_free(&ui->checkout);
        ui->checkout_active = 0;
    } else {
        ui_message(ui, ui->checkout.error);
        checkout_free(&ui->checkout);
        ui->checkout_active = 0;
    }
}

static void ui_open_file(Ui *ui)
{
    char error[512];

    if (ed_load(&ui->editor, ui->filename, error, sizeof(error))) {
        ui->editor.cursor = 0;
        ui->editor.scroll = 0;
        ui->column_scroll = 0;
        ui_project_from_file(ui);
        ui_message(ui, "File loaded.");
    } else {
        ui_message(ui, error);
    }
}

static int ui_save_file(Ui *ui)
{
    char error[512];

    if (!ed_save(&ui->editor, ui->filename, error, sizeof(error))) {
        ui_message(ui, error);
        return 0;
    }
    ui_message(ui, "File saved.");
    return 1;
}

static void ui_build(Ui *ui)
{
    char error[512];
    char output[1024];

    if (ui->editor.modified && !ui_save_file(ui))
        return;
    ui_message(ui, "Building synchronously; see T:amiwork-build.log.");
    ui_draw(ui);
    if (build_compile_language(ui->filename, ui->language, error, sizeof(error))) {
        if (build_output_path(ui->filename, output, sizeof(output)))
            snprintf(ui->status, sizeof(ui->status), "Built %.500s", output);
        else
            ui_message(ui, "Build succeeded.");
    } else {
        ui_message(ui, error);
    }
}

static void ui_make(Ui *ui)
{
    char error[512];

    ui_message(ui, "Running GCC:bin/make; see T:amiwork-build.log.");
    ui_draw(ui);
    ui_message(ui, build_make(ui->project, error, sizeof(error)) ?
                    "Make completed." : error);
}

static void ui_close_display(Ui *ui)
{
    if (ui->window) {
        CloseWindow(ui->window);
        ui->window = NULL;
    }
    if (ui->screen) {
        if (ui->rtg)
            UnlockPubScreen(NULL, ui->screen);
        else
            CloseScreen(ui->screen);
        ui->screen = NULL;
    }
}

static int ui_open_display(Ui *ui, int rtg)
{
    ULONG idcmp = IDCMP_CLOSEWINDOW | IDCMP_VANILLAKEY | IDCMP_RAWKEY |
                  IDCMP_MOUSEBUTTONS;

    ui->rtg = rtg;
    if (rtg) {
        ui->screen = LockPubScreen(NULL);
        if (!ui->screen)
            return 0;
        ui->window = OpenWindowTags(NULL,
            WA_Left, 0, WA_Top, 0, WA_Width, UI_WIDTH, WA_Height, UI_HEIGHT,
            WA_IDCMP, idcmp, WA_PubScreen, ui->screen,
            WA_Borderless, TRUE, WA_Activate, TRUE, WA_RMBTrap, TRUE,
            TAG_DONE);
    } else {
        ui->screen = OpenScreenTags(NULL,
            SA_Width, UI_WIDTH, SA_Height, UI_HEIGHT, SA_Depth, 2,
            SA_DisplayID, PAL_MONITOR_ID | HIRES_KEY,
            SA_Title, (ULONG)"AmiWork AGA", TAG_DONE);
        if (!ui->screen)
            return 0;
        SetRGB32(&ui->screen->ViewPort, 0, 0, 0, 0);
        SetRGB32(&ui->screen->ViewPort, 1, 0xffffffffUL, 0xffffffffUL, 0xffffffffUL);
        SetRGB32(&ui->screen->ViewPort, 2, 0x3333ffffUL, 0x9999ffffUL, 0xffffffffUL);
        SetRGB32(&ui->screen->ViewPort, 3, 0xffffffffUL, 0xaaaa0000UL, 0x33330000UL);
        ui->window = OpenWindowTags(NULL,
            WA_Left, 0, WA_Top, 0, WA_Width, UI_WIDTH, WA_Height, UI_HEIGHT,
            WA_IDCMP, idcmp, WA_CustomScreen, ui->screen,
            WA_Borderless, TRUE, WA_Activate, TRUE, WA_RMBTrap, TRUE,
            TAG_DONE);
    }
    if (!ui->window) {
        ui_close_display(ui);
        return 0;
    }
    return 1;
}

static void ui_switch_display(Ui *ui)
{
    int previous = ui->rtg;
    int requested = !previous;

    ui_close_display(ui);
    if (!ui_open_display(ui, requested)) {
        if (!ui_open_display(ui, previous)) {
            ui_message(ui, "Cannot reopen a display; Quit is unavailable.");
            return;
        }
        ui_message(ui, "Requested display mode is unavailable.");
    } else {
        ui_message(ui, requested ? "RTG public-screen mode." : "AGA PAL high-resolution mode.");
    }
    ui_draw(ui);
}

static char *ui_focused_field(Ui *ui, size_t *size)
{
    switch (ui->focus) {
    case 1: *size = sizeof(ui->repository); return ui->repository;
    case 2: *size = sizeof(ui->destination); return ui->destination;
    case 3: *size = sizeof(ui->filename); return ui->filename;
    case 4: *size = sizeof(ui->project); return ui->project;
    default: *size = 0; return NULL;
    }
}

static int ui_action(Ui *ui, int action)
{
    switch (action) {
    case 0: if (ui->checkout_active) ui_checkout_cancel(ui); else ui_checkout(ui); break;
    case 1: ui_open_file(ui); break;
    case 2: ui_save_file(ui); break;
    case 3:
        ui->language = (BuildLanguage)((ui->language + 1) % BUILD_LANG_COUNT);
        snprintf(ui->status, sizeof(ui->status), "Build language: %s.",
                 build_language_name(ui->language));
        break;
    case 4: ui_build(ui); break;
    case 5: ui_make(ui); break;
    case 6: ui_switch_display(ui); return 0;
    case 7: return 1;
    default: break;
    }
    return 0;
}

static int ui_mouse(Ui *ui, int x, int y)
{
    if (y >= 12 && y < 22) ui->focus = 1;
    else if (y >= 24 && y < 34) ui->focus = 2;
    else if (y >= 36 && y < 46) ui->focus = 3;
    else if (y >= 48 && y < 58) ui->focus = 4;
    else if (y >= 62 && y <= 77 && x >= 0 && x < 640)
        return ui_action(ui, x / 80);
    else if (y >= UI_EDITOR_TOP && y < UI_EDITOR_TOP + UI_EDITOR_LINES * 8) {
        size_t column = (size_t)(x > 0 ? x / 8 : 0) + ui->column_scroll;
        size_t line = ui->editor.scroll + (size_t)((y - UI_EDITOR_TOP) / 8);
        ui->focus = 0;
        ui->editor.cursor = ed_offset(&ui->editor, line, column);
        ui_cursor_visible(ui);
    }
    return 0;
}

static void ui_vanilla(Ui *ui, unsigned char ch)
{
    size_t size;
    char *field = ui_focused_field(ui, &size);

    if (ch == 9) {
        ui->focus = (ui->focus + 1) % 5;
        return;
    }
    if (ui->focus == 0) {
        if (ch == 13) {
            ed_insert(&ui->editor, '\n');
        } else if (ch == 8) {
            if (ui->editor.cursor)
                ed_delete(&ui->editor, ui->editor.cursor - 1U, 1);
        } else if (ch >= 32 && ch < 127) {
            ed_insert(&ui->editor, ch);
        }
        ui_cursor_visible(ui);
        return;
    }
    if (!field)
        return;
    if (ch == 8) {
        size_t length = strlen(field);
        if (length)
            field[length - 1U] = '\0';
    } else if (ch == 13) {
        if (ui->focus == 1) {
            if (ui->checkout_active) ui_checkout_cancel(ui);
            else ui_checkout(ui);
        } else if (ui->focus == 3) ui_open_file(ui);
    } else if (ch >= 32 && ch < 127 && strlen(field) + 1U < size) {
        size_t length = strlen(field);
        field[length] = (char)ch;
        field[length + 1U] = '\0';
    }
}

static void ui_rawkey(Ui *ui, UWORD code)
{
    size_t line, column;

    if (code & IECODE_UP_PREFIX)
        return;
    if (ui->focus != 0)
        return;
    ed_position(&ui->editor, ui->editor.cursor, &line, &column);
    switch (code) {
    case 0x4c: if (line) ui->editor.cursor = ed_offset(&ui->editor, line - 1U, column); break;
    case 0x4d: ui->editor.cursor = ed_offset(&ui->editor, line + 1U, column); break;
    case 0x4e: if (ui->editor.cursor < ui->editor.length) ui->editor.cursor++; break;
    case 0x4f: if (ui->editor.cursor) ui->editor.cursor--; break;
    case 0x46: ed_delete(&ui->editor, ui->editor.cursor, 1); break;
    case 0x41:
        if (ui->editor.cursor) ed_delete(&ui->editor, ui->editor.cursor - 1U, 1);
        break;
    default: break;
    }
    ui_cursor_visible(ui);
}

int ui_run(char *error, size_t error_size)
{
    Ui ui;
    int running = 1;
    int ok = 0;

    memset(&ui, 0, sizeof(ui));
    ed_init(&ui.editor);
    ui.language = BUILD_LANG_C;
    ui.rtg = 1;
    snprintf(ui.destination, sizeof(ui.destination), "PROGDIR:src");
    snprintf(ui.filename, sizeof(ui.filename), "PROGDIR:README.md");
    snprintf(ui.project, sizeof(ui.project), "PROGDIR:");
    ui.font_attr.ta_Name = (STRPTR)"topaz.font";
    ui.font_attr.ta_YSize = 8;
    ui.font_attr.ta_Style = FS_NORMAL;
    ui.font_attr.ta_Flags = FPF_ROMFONT;

    IntuitionBase = (struct IntuitionBase *)OpenLibrary((CONST_STRPTR)"intuition.library", 39);
    GfxBase = (struct GfxBase *)OpenLibrary((CONST_STRPTR)"graphics.library", 39);
    if (!IntuitionBase || !GfxBase) {
        snprintf(error, error_size, "Intuition and graphics libraries v39+ are required");
        goto done;
    }
    ui.font = OpenFont(&ui.font_attr);
    if (!ui.font) {
        snprintf(error, error_size, "Cannot open Topaz 8 ROM font");
        goto done;
    }
    if (!ui_open_display(&ui, 1) && !ui_open_display(&ui, 0)) {
        snprintf(error, error_size, "Cannot open an RTG/public screen or AGA screen");
        goto done;
    }
    ed_set_text(&ui.editor,
        "/* AmiWork: select Repo, Dest, File or Make with the mouse. */\n"
        "/* Lang cycles GNU frontends; Build compiles the current file. */\n",
        sizeof("/* AmiWork: select Repo, Dest, File or Make with the mouse. */\n"
               "/* Lang cycles GNU frontends; Build compiles the current file. */\n") - 1U);
    ui.editor.modified = 0;
    ui_message(&ui, "Ready. Checkout downloads a GitHub default-branch ZIP snapshot.");
    ui_draw(&ui);

    while (running) {
        struct IntuiMessage *message;
        if (ui.checkout_active)
            Delay(1);
        else
            Wait(1UL << ui.window->UserPort->mp_SigBit);
        while ((message = (struct IntuiMessage *)GetMsg(ui.window->UserPort)) != NULL) {
            ULONG class = message->Class;
            UWORD code = message->Code;
            int x = message->MouseX;
            int y = message->MouseY;
            ReplyMsg((struct Message *)message);
            if (!ui.window)
                continue;
            switch (class) {
            case IDCMP_CLOSEWINDOW: running = 0; break;
            case IDCMP_VANILLAKEY: ui_vanilla(&ui, (unsigned char)code); break;
            case IDCMP_RAWKEY: ui_rawkey(&ui, code); break;
            case IDCMP_MOUSEBUTTONS:
                if (code == SELECTUP && ui_mouse(&ui, x, y)) running = 0;
                break;
            default: break;
            }
        }
        if (ui.checkout_active)
            ui_checkout_poll(&ui);
        if (ui.window)
            ui_draw(&ui);
        else
            running = 0;
        if (SetSignal(0, SIGBREAKF_CTRL_C) & SIGBREAKF_CTRL_C)
            running = 0;
    }
    ok = 1;

done:
    if (ui.checkout_active)
        checkout_cancel(&ui.checkout);
    checkout_free(&ui.checkout);
    ui_close_display(&ui);
    if (ui.font)
        CloseFont(ui.font);
    if (GfxBase)
        CloseLibrary((struct Library *)GfxBase);
    if (IntuitionBase)
        CloseLibrary((struct Library *)IntuitionBase);
    GfxBase = NULL;
    IntuitionBase = NULL;
    ed_free(&ui.editor);
    if (ok && error && error_size)
        error[0] = '\0';
    return ok;
}
