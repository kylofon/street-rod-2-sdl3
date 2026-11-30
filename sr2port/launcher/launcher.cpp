// launcher.cpp -- the launcher window.
#include "launcher.h"

#include <wx/artprov.h>
#include <wx/button.h>
#include <wx/checkbox.h>
#include <wx/choice.h>
#include <wx/dialog.h>
#include <wx/dirdlg.h>
#include <wx/filedlg.h>
#include <wx/filename.h>
#include <wx/hyperlink.h>
#include <wx/radiobox.h>
#include <wx/menu.h>
#include <wx/msgdlg.h>
#include <wx/panel.h>
#include <wx/radiobut.h>
#include <wx/simplebook.h>
#include <wx/sizer.h>
#include <wx/statbmp.h>
#include <wx/statbox.h>
#include <wx/stattext.h>
#include <wx/textctrl.h>

#ifdef __WXMSW__
#include <wx/msw/wrapcctl.h>
#include <shellapi.h>
#endif

#include "icon.h"
#include "settings.h"
#include "version.h"

const char* const APP_TITLE = "Street Rod 2";

namespace {

const char* const WEBSITE = "https://kkania.com";
const char* const SUPPORT = "https://buymeacoffee.com/krzysztofkania";
const char* const SECTION = SETTINGS_SECTION;

const int MIN_SCALE = 1, MAX_SCALE = 6;
// The Game settings items, in the menu's order, and the book's page each one opens.
const int ID_OPTIONS = wxID_HIGHEST + 1, ID_GRAPHICS = wxID_HIGHEST + 2, ID_SOUND = wxID_HIGHEST + 3,
          ID_KEY_BINDINGS = wxID_HIGHEST + 4, ID_ABOUT = wxID_HIGHEST + 5;
const int PAGE_MAIN = 0, PAGE_OPTIONS = 1, PAGE_GRAPHICS = 2, PAGE_SOUND = 3, PAGE_KEYS = 4;
const int SETTINGS_ITEMS[] = {ID_OPTIONS, ID_GRAPHICS, ID_SOUND, ID_KEY_BINDINGS};
// The window's client width in DIP: every page, or the wide one for a page that can't fit in it.
const int PAGE_WIDTH = 520, WIDE_PAGE_WIDTH = 780;
// The status line wraps at this width (DIP): the page less the margins, the box and the warning icon.
const int STATUS_WIDTH = 440;

#ifdef __WXMSW__
HRESULT CALLBACK AboutCallback(HWND hwnd, UINT msg, WPARAM, LPARAM lp, LONG_PTR) {
    if (msg == TDN_HYPERLINK_CLICKED)
        ShellExecuteW(hwnd, L"open", reinterpret_cast<LPCWSTR>(lp), nullptr, nullptr, SW_SHOWNORMAL);
    return S_OK;
}
#else
// A label and a link on one line, for the portable About box.
void AddLink(wxWindow* parent, wxSizer* sizer, const wxString& label, const wxString& text, const wxString& url) {
    auto* line = new wxBoxSizer(wxHORIZONTAL);
    line->Add(new wxStaticText(parent, wxID_ANY, label + " "), 0, wxALIGN_CENTER_VERTICAL);
    line->Add(new wxHyperlinkCtrl(parent, wxID_ANY, text, url), 0, wxALIGN_CENTER_VERTICAL);
    sizer->Add(line);
}
#endif

// The blue (i) with `text` as its tooltip, in place of a note on the page.
wxStaticBitmap* InfoIcon(wxWindow* parent, const wxString& text) {
    auto* icon = new wxStaticBitmap(parent, wxID_ANY, wxArtProvider::GetBitmapBundle(wxART_INFORMATION, wxART_MENU));
    icon->SetToolTip(text);
    return icon;
}

// A label, a text field and a Browse button in a row of a two-column grid.
wxTextCtrl* PathRow(wxWindow* parent, wxFlexGridSizer* grid, const wxString& label, const wxString& tip,
                    wxButton** browse) {
    grid->Add(new wxStaticText(parent, wxID_ANY, label), 0, wxALIGN_CENTER_VERTICAL);
    auto* row = new wxBoxSizer(wxHORIZONTAL);
    auto* text = new wxTextCtrl(parent, wxID_ANY, wxEmptyString, wxDefaultPosition, wxSize(parent->FromDIP(300), -1));
    text->SetToolTip(tip);
    *browse = new wxButton(parent, wxID_ANY, "B&rowse...");
    row->Add(text, 1, wxALIGN_CENTER_VERTICAL | wxRIGHT, parent->FromDIP(8));
    row->Add(*browse, 0, wxALIGN_CENTER_VERTICAL);
    grid->Add(row, 1, wxEXPAND);
    return text;
}

wxString SavesText(int n) {
    return n == 0 ? wxString("no saved games") : n == 1 ? wxString("1 saved game") : wxString::Format("%d saved games", n);
}

}  // namespace

LauncherFrame::LauncherFrame()
    : wxFrame(nullptr, wxID_ANY, APP_TITLE, wxDefaultPosition, wxDefaultSize,
              wxDEFAULT_FRAME_STYLE & ~(wxRESIZE_BORDER | wxMAXIMIZE_BOX)) {
    SetIcons(AppIcons());
    topmost_ = settings::GetInt("Preferences", "AlwaysOnTop", 0) != 0;
    if (topmost_) SetWindowStyleFlag(GetWindowStyleFlag() | wxSTAY_ON_TOP);
    bindings_ = keys::Load();
    edited_ = bindings_;

    // The launcher and, in its place while one is open, the Game settings pages (PAGE_*).
    book_ = new wxSimplebook(this);
    book_->AddPage(CreateMainPage(book_), "Game");
    book_->AddPage(CreateOptionsPage(book_), "Options");
    book_->AddPage(CreateGraphicsPage(book_), "Graphics");
    book_->AddPage(CreateSoundPage(book_), "Sound");
    book_->AddPage(CreateKeysPage(book_), "Key bindings");
    auto* all = new wxBoxSizer(wxVERTICAL);
    all->Add(book_, 1, wxEXPAND);
    SetSizer(all);
    CreateMenus();

    // Settings from the last run (validated by OptionsFromSettings).
    const GameOptions saved = OptionsFromSettings();
    const wxString dir = settings::GetString(SECTION, "GameFolder", "");
    const wxString program = settings::GetString(SECTION, "Program", "");
    folder_->ChangeValue(dir.empty() ? DefaultGameDir() : dir);
    program_->ChangeValue(program.empty() ? DefaultProgram() : program);
    ShowOptions(saved);
    ShowEditedKeys();
    loading_ = false;
    UpdateState();

    Bind(wxEVT_ACTIVATE, [this](wxActivateEvent& event) {
        if (event.GetActive()) UpdateState();  // files may have been copied in, games saved meanwhile
        event.Skip();
    });
    Bind(wxEVT_CLOSE_WINDOW, [this](wxCloseEvent&) {
        // A page left open is cancelled: only applied settings are kept.
        if (book_->GetSelection() != PAGE_MAIN) ShowOptions(before_);
        Save();
        Destroy();
    });
    // Esc leaves a settings page as Cancel does.
    Bind(wxEVT_CHAR_HOOK, [this](wxKeyEvent& event) {
        if (event.GetKeyCode() == WXK_ESCAPE && book_->GetSelection() != PAGE_MAIN)
            ClosePage(false);
        else
            event.Skip();
    });

    FitPage();
    if (!settings::RestoreWindowPosition(SECTION, this)) Centre();
}

wxWindow* LauncherFrame::CreateMainPage(wxWindow* parent) {
    auto* page = new wxPanel(parent);
    const int margin = FromDIP(12), gap = FromDIP(8), small = FromDIP(4);

    // Game files
    auto* filesBox = new wxStaticBoxSizer(wxVERTICAL, page, "Game files");
    wxWindow* fb = filesBox->GetStaticBox();
    auto* filesGrid = new wxFlexGridSizer(2, gap, gap);
    filesGrid->AddGrowableCol(1);
    wxButton* browseFolder = nullptr;
    wxButton* browseProgram = nullptr;
    folder_ = PathRow(fb, filesGrid, "&Folder:",
                      "The folder with the original game's files (SR.EXE, LIB1, LIB2, LIB3 and SR2_DATA). "
                      "The game saves its games (HOTROD0..14.SAV) in this folder, so it must be writable "
                      "(not under Program Files).",
                      &browseFolder);
    program_ = PathRow(fb, filesGrid, "&Program:", "sr2port, the game.", &browseProgram);
    auto* statusRow = new wxBoxSizer(wxHORIZONTAL);
    statusIcon_ = new wxStaticBitmap(fb, wxID_ANY, wxArtProvider::GetBitmapBundle(wxART_WARNING, wxART_MENU));
    statusNote_ = new wxStaticText(fb, wxID_ANY, wxEmptyString);
    statusRow->Add(statusIcon_, 0, wxALIGN_CENTER_VERTICAL | wxRIGHT, small);
    statusRow->Add(statusNote_, 1, wxALIGN_CENTER_VERTICAL);
    filesBox->Add(filesGrid, 0, wxEXPAND | wxLEFT | wxRIGHT | wxTOP, gap);
    filesBox->Add(statusRow, 0, wxEXPAND | wxALL, gap);
    folder_->Bind(wxEVT_TEXT, [this](wxCommandEvent&) {
        if (!loading_) UpdateState();
    });
    program_->Bind(wxEVT_TEXT, [this](wxCommandEvent&) {
        if (!loading_) UpdateState();
    });
    browseFolder->Bind(wxEVT_BUTTON, [this](wxCommandEvent&) { BrowseFolder(); });
    browseProgram->Bind(wxEVT_BUTTON, [this](wxCommandEvent&) { BrowseProgram(); });

    // Buttons
    auto* buttons = new wxBoxSizer(wxHORIZONTAL);
    play_ = new wxButton(page, wxID_ANY, "&Play");
    auto* close = new wxButton(page, wxID_CLOSE, "Close");
    buttons->AddStretchSpacer();
    buttons->Add(play_, 0, wxRIGHT, gap);
    buttons->Add(close);
    play_->SetDefault();
    play_->Bind(wxEVT_BUTTON, [this](wxCommandEvent&) { Play(); });
    close->Bind(wxEVT_BUTTON, [this](wxCommandEvent&) { Close(); });

    auto* all = new wxBoxSizer(wxVERTICAL);
    all->Add(filesBox, 1, wxEXPAND | wxLEFT | wxRIGHT | wxTOP, margin);
    all->Add(buttons, 0, wxEXPAND | wxALL, margin);
    page->SetSizer(all);
    return page;
}

// A Game settings page around `body`, then [Default] Apply / Cancel. Only a page of several sections has a
// bold heading (`title`, empty for none), with an (i) after it whose tooltip is `info`; on a page without one
// the body starts at the top margin.
void LauncherFrame::SetPageSizer(wxWindow* page, const wxString& title, const wxString& info, wxSizer* body,
                                 wxButton* defaults) {
    const int margin = FromDIP(12), gap = FromDIP(8);

    auto* buttons = new wxBoxSizer(wxHORIZONTAL);
    auto* apply = new wxButton(page, wxID_APPLY, "&Apply");
    apply->SetToolTip("Keep these settings and go back.");
    auto* cancel = new wxButton(page, wxID_CANCEL, "Cancel");
    cancel->SetToolTip("Go back without changing them (Esc).");
    if (defaults) buttons->Add(defaults);
    buttons->AddStretchSpacer();
    buttons->Add(apply, 0, wxRIGHT, gap);
    buttons->Add(cancel);
    apply->Bind(wxEVT_BUTTON, [this](wxCommandEvent&) { ClosePage(true); });
    cancel->Bind(wxEVT_BUTTON, [this](wxCommandEvent&) { ClosePage(false); });

    auto* all = new wxBoxSizer(wxVERTICAL);
    if (!title.empty()) {
        auto* headingRow = new wxBoxSizer(wxHORIZONTAL);
        auto* heading = new wxStaticText(page, wxID_ANY, title);
        heading->SetFont(GetFont().Bold().Scaled(1.2f));
        headingRow->Add(heading, 0, wxALIGN_CENTER_VERTICAL);
        if (!info.empty()) headingRow->Add(InfoIcon(page, info), 0, wxALIGN_CENTER_VERTICAL | wxLEFT, FromDIP(6));
        all->Add(headingRow, 0, wxLEFT | wxRIGHT | wxTOP, margin);
    }
    all->Add(body, 1, wxEXPAND | wxLEFT | wxRIGHT | wxTOP, margin);
    all->Add(buttons, 0, wxEXPAND | wxALL, margin);
    page->SetSizer(all);
}

wxWindow* LauncherFrame::CreateOptionsPage(wxWindow* parent) {
    auto* page = new wxPanel(parent);
    const int gap = FromDIP(8);

    auto* body = new wxBoxSizer(wxVERTICAL);
    demo_ = new wxCheckBox(page, wxID_ANY, "&Demo: the game plays itself (Esc ends it)");
    demo_->SetToolTip("The original's \"demo\" switch: a self-running game.");
    noMouse_ = new wxCheckBox(page, wxID_ANY, "No &mouse (keyboard and joystick only)");
    noMouse_->SetToolTip("The original's \"nomouse\" switch.");
    noUemem_ = new wxCheckBox(page, wxID_ANY, "No &upper memory (nouemem)");
    noUemem_->SetToolTip("The original's \"nouemem\" switch: the pictures aren't parked in upper/expanded memory.");
    body->Add(demo_);
    body->Add(noMouse_, 0, wxTOP, gap);
    body->Add(noUemem_, 0, wxTOP, gap);

    // One section: no heading. That these are the original's switches each tooltip says.
    SetPageSizer(page, wxEmptyString, wxEmptyString, body);
    return page;
}

// The game's window and the original's video menu.
wxWindow* LauncherFrame::CreateGraphicsPage(wxWindow* parent) {
    auto* page = new wxPanel(parent);
    const int gap = FromDIP(8);

    // The game's window.
    auto* windowBox = new wxStaticBoxSizer(wxVERTICAL, page, "Window");
    wxWindow* wb = windowBox->GetStaticBox();
    auto* grid = new wxFlexGridSizer(2, gap, gap);
    grid->Add(new wxStaticText(wb, wxID_ANY, "&Window size:"), 0, wxALIGN_CENTER_VERTICAL);
    scale_ = new wxChoice(wb, wxID_ANY);
    for (int s = MIN_SCALE; s <= MAX_SCALE; ++s) scale_->Append(wxString::Format(L"%d × %d", 320 * s, 240 * s));
    scale_->SetToolTip("The window's size when the game starts. Alt+Enter switches to full screen.");
    grid->Add(scale_, 0, wxEXPAND);
    fullscreen_ = new wxCheckBox(wb, wxID_ANY, "Start in f&ull screen (Alt+Enter switches)");
    windowBox->Add(grid, 0, wxLEFT | wxRIGHT | wxTOP, gap);
    windowBox->Add(fullscreen_, 0, wxALL, gap);
    auto* body = new wxBoxSizer(wxVERTICAL);
    body->Add(windowBox, 0, wxEXPAND);

    // The original's video menu, answered here so that sr2port skips its text screen. CGA, Hercules and
    // Tandy are listed as in the original but greyed out (so without mnemonics): the port has no driver for
    // them; EGA runs through the same driver as VGA.
    wxArrayString gfx;
    gfx.Add("CGA (not supported by the port)");
    gfx.Add("&EGA (shown as VGA)");
    gfx.Add("&VGA");
    gfx.Add("Hercules (not supported by the port)");
    gfx.Add("Tandy (not supported by the port)");
    graphics_ = new wxRadioBox(page, wxID_ANY, "Video", wxDefaultPosition, wxDefaultSize, gfx, 1, wxRA_SPECIFY_COLS);
    for (int n = 0; n < 5; ++n) graphics_->Enable(n, GraphicsSupported(static_cast<Graphics>(n)));
    graphics_->SetToolTip("The original's video menu. The port draws the VGA 16-colour screen.");
    body->Add(graphics_, 0, wxEXPAND | wxTOP, gap);

    // Two boxes (Window, Video): the heading, with the page's (i).
    SetPageSizer(page, "Graphics",
                 "The game's window, and the original's video menu (answered here so the game skips it).", body);
    return page;
}

wxWindow* LauncherFrame::CreateSoundPage(wxWindow* parent) {
    auto* page = new wxPanel(parent);

    const int gap = FromDIP(8);

    // The original's sound options menu, answered here so that sr2port skips its text screen. Radio buttons
    // in a box rather than a wxRadioBox, so that the page's (i) can end the first row.
    auto* box = new wxStaticBoxSizer(wxVERTICAL, page, "Sound");
    wxWindow* sb = box->GetStaticBox();
    const wxString tip = "The original's sound options menu: AdLib (emulated) or the PC speaker.";
    adlib_ = new wxRadioButton(sb, wxID_ANY, "Ad&Lib (music and effects)", wxDefaultPosition, wxDefaultSize,
                               wxRB_GROUP);  // &A is Apply's
    adlib_->SetToolTip(tip);
    speaker_ = new wxRadioButton(sb, wxID_ANY, "&Normal (PC speaker)");
    speaker_->SetToolTip(tip);
    auto* first = new wxBoxSizer(wxHORIZONTAL);
    first->Add(adlib_, 0, wxALIGN_CENTER_VERTICAL);
    first->Add(InfoIcon(sb, "The original's sound options menu, answered here so the game skips it."), 0,
               wxALIGN_CENTER_VERTICAL | wxLEFT, FromDIP(6));
    box->Add(first, 0, wxLEFT | wxRIGHT | wxTOP, gap);
    box->Add(speaker_, 0, wxALL, gap);
    auto* body = new wxBoxSizer(wxVERTICAL);
    body->Add(box, 0, wxEXPAND);

    // One box: no heading.
    SetPageSizer(page, wxEmptyString, wxEmptyString, body);
    return page;
}

wxWindow* LauncherFrame::CreateKeysPage(wxWindow* parent) {
    auto* page = new wxPanel(parent);
    const int margin = FromDIP(12), gap = FromDIP(8), small = FromDIP(4);

    // A box per group with a label and a key button per action. Game shares its column with the keys
    // that can't be changed.
    wxStaticBoxSizer* boxes[keys::GROUP_COUNT];
    wxFlexGridSizer* grids[keys::GROUP_COUNT];
    for (int g = 0; g < keys::GROUP_COUNT; ++g) {
        boxes[g] = new wxStaticBoxSizer(wxVERTICAL, page, keys::GROUP_TITLES[g]);
        grids[g] = new wxFlexGridSizer(2, small, gap);
        grids[g]->AddGrowableCol(1);
        boxes[g]->Add(grids[g], 0, wxEXPAND | wxALL, gap);
    }
    for (int i = 0; i < keys::ACTION_COUNT; ++i) {
        const keys::Action& a = keys::ACTIONS[i];
        wxWindow* box = boxes[a.group]->GetStaticBox();
        grids[a.group]->Add(new wxStaticText(box, wxID_ANY, a.label), 0, wxALIGN_CENTER_VERTICAL);
        auto* button = new wxButton(box, wxID_ANY, wxEmptyString, wxDefaultPosition, wxSize(FromDIP(100), -1));
        button->Bind(wxEVT_BUTTON, [this, i](wxCommandEvent&) { ChangeKey(i); });
        grids[a.group]->Add(button, 0, wxEXPAND);
        keyButtons_.push_back(button);
    }
    auto* fixedBox = new wxStaticBoxSizer(wxVERTICAL, page, "Keys that keep their job");
    wxWindow* xb = fixedBox->GetStaticBox();
    auto* fixedGrid = new wxFlexGridSizer(2, small, FromDIP(16));
    std::vector<wxStaticText*> whats;
    int keysWidth = 0;
    const auto fixedRow = [&](const wxString& keyText, const wxString& what) {
        auto* keyLabel = new wxStaticText(xb, wxID_ANY, keyText);
        keysWidth = wxMax(keysWidth, keyLabel->GetBestSize().x);
        fixedGrid->Add(keyLabel);
        whats.push_back(new wxStaticText(xb, wxID_ANY, what));
        fixedGrid->Add(whats.back());
    };
    for (int i = 0; i < keys::FIXED_COUNT; ++i) fixedRow(keys::FIXED[i].keys, keys::FIXED[i].what);
    fixedRow("Gamepad", "stick or D-pad steers, gas and brake; A clicks and shifts");
    // The descriptions wrap to what is left of the column (half the wide page) beside the keys, with a gap to
    // spare for the box's frame.
    int boxTop = 0, boxSide = 0;
    fixedBox->GetStaticBox()->GetBordersForSizer(&boxTop, &boxSide);
    const int column = (FromDIP(WIDE_PAGE_WIDTH) - 3 * margin) / 2;
    for (wxStaticText* what : whats) what->Wrap(column - 2 * boxSide - 3 * gap - keysWidth - FromDIP(16));
    fixedBox->Add(fixedGrid, 0, wxALL, gap);

    auto* left = new wxBoxSizer(wxVERTICAL);
    left->Add(boxes[keys::DRIVING], 0, wxEXPAND);
    left->Add(boxes[keys::GAME], 0, wxEXPAND | wxTOP, margin);
    auto* columns = new wxBoxSizer(wxHORIZONTAL);
    columns->Add(left, 1, wxEXPAND);  // the columns share the page's width
    columns->Add(fixedBox, 1, wxEXPAND | wxLEFT, margin);

    auto* defaults = new wxButton(page, wxID_ANY, "&Default");
    defaults->SetToolTip("Put every key back as the game has it.");
    defaults->Bind(wxEVT_BUTTON, [this](wxCommandEvent&) {
        edited_ = keys::Defaults();
        ShowEditedKeys();
    });

    SetPageSizer(page, "Key bindings",
                 "Click a key to change it. Keys are the keyboard's places, whatever its layout. "
                 "The driving keys change only while driving: in the garage and the menus the "
                 "arrows and Space still move the pointer and click.",
                 columns, defaults);
    page->FindWindow(wxID_APPLY)->SetToolTip("Keep these keys and go back.");
    page->FindWindow(wxID_CANCEL)->SetToolTip("Go back without changing the keys (Esc).");
    return page;
}

void LauncherFrame::CreateMenus() {
    auto* file = new wxMenu;
    file->Append(wxID_PREFERENCES, wxString::FromUTF8("&Preferences…"));
    file->AppendSeparator();
    file->Append(wxID_EXIT, "E&xit\tAlt+F4");
    auto* settingsMenu = new wxMenu;
    settingsMenu->Append(ID_OPTIONS, wxString::FromUTF8("&Options…"));
    settingsMenu->Append(ID_GRAPHICS, wxString::FromUTF8("&Graphics…"));
    settingsMenu->Append(ID_SOUND, wxString::FromUTF8("&Sound…"));
    settingsMenu->Append(ID_KEY_BINDINGS, wxString::FromUTF8("&Key bindings…"));

    auto* bar = new wxMenuBar;
    bar->Append(file, "&File");
    bar->Append(settingsMenu, "&Game settings");
#ifndef __WXMSW__
    auto* about = new wxMenu;
    about->Append(ID_ABOUT, wxString::FromUTF8("&About ") + APP_TITLE + wxString::FromUTF8("…"));
    bar->Append(about, "A&bout");
#endif
    SetMenuBar(bar);
#ifdef __WXMSW__
    // A top-level About item that acts straight away, which wxWidgets menus
    // can't express; MSWWindowProc handles its command.
    const HMENU native = static_cast<HMENU>(bar->GetHMenu());
    AppendMenuW(native, MF_STRING, ID_ABOUT, L"A&bout");
    DrawMenuBar(static_cast<HWND>(GetHWND()));
#endif

    Bind(wxEVT_MENU, [this](wxCommandEvent&) { Close(); }, wxID_EXIT);
    Bind(wxEVT_MENU, [this](wxCommandEvent&) { Preferences(); }, wxID_PREFERENCES);
    Bind(wxEVT_MENU, [this](wxCommandEvent&) { OpenPage(PAGE_OPTIONS); }, ID_OPTIONS);
    Bind(wxEVT_MENU, [this](wxCommandEvent&) { OpenPage(PAGE_GRAPHICS); }, ID_GRAPHICS);
    Bind(wxEVT_MENU, [this](wxCommandEvent&) { OpenPage(PAGE_SOUND); }, ID_SOUND);
    Bind(wxEVT_MENU, [this](wxCommandEvent&) { OpenPage(PAGE_KEYS); }, ID_KEY_BINDINGS);
    Bind(wxEVT_MENU, [this](wxCommandEvent&) { About(); }, ID_ABOUT);
}

#ifdef __WXMSW__
WXLRESULT LauncherFrame::MSWWindowProc(WXUINT msg, WXWPARAM wParam, WXLPARAM lParam) {
    if (msg == WM_COMMAND && LOWORD(wParam) == ID_ABOUT && lParam == 0) {
        CallAfter([this] { About(); });
        return 0;
    }
    return wxFrame::MSWWindowProc(msg, wParam, lParam);
}
#endif

// The client width for `page`: PAGE_WIDTH, or WIDE_PAGE_WIDTH for a page that can't fit in it (wider still
// only if even that is too narrow). Every page shows the same width; only the height follows the page.
int LauncherFrame::FitWidth(wxWindow* page) const {
    const int best = page->GetBestSize().x;
    return best <= FromDIP(PAGE_WIDTH) ? FromDIP(PAGE_WIDTH) : wxMax(best, FromDIP(WIDE_PAGE_WIDTH));
}

void LauncherFrame::FitPage() {
    wxWindow* page = book_->GetCurrentPage();
    SetClientSize(FitWidth(page), page->GetBestSize().y);
}

void LauncherFrame::ShowEditedKeys() {
    for (int i = 0; i < keys::ACTION_COUNT; ++i) {
        const wxString name = keys::Name(edited_[i]);
        // Buttons treat '&' as a mnemonic marker.
        wxString label = name;
        label.Replace("&", "&&");
        keyButtons_[i]->SetLabel(label);
        keyButtons_[i]->SetToolTip(wxString::Format("%s: %s. Click to change it.", keys::ACTIONS[i].label, name));
        // A key that differs from the game's own stands out.
        wxFont font = keyButtons_[i]->GetParent()->GetFont();
        if (edited_[i] != keys::ACTIONS[i].def) font.MakeBold();
        keyButtons_[i]->SetFont(font);
    }
    book_->GetPage(PAGE_KEYS)->Layout();
}

void LauncherFrame::OpenPage(int page) {
    if (book_->GetSelection() != PAGE_MAIN) return;
    before_ = EditedOptions();  // Cancel goes back to these
    if (page == PAGE_KEYS) {
        edited_ = bindings_;
        ShowEditedKeys();
    }
    book_->ChangeSelection(page);
    FitPage();
    for (int id : SETTINGS_ITEMS) GetMenuBar()->Enable(id, false);
    SetDefaultItem(book_->GetPage(page)->FindWindow(wxID_APPLY));
    wxWindow* first = page == PAGE_OPTIONS    ? static_cast<wxWindow*>(demo_)
                      : page == PAGE_GRAPHICS ? static_cast<wxWindow*>(scale_)
                      : page == PAGE_SOUND    ? static_cast<wxWindow*>(speaker_->GetValue() ? speaker_ : adlib_)
                                              : static_cast<wxWindow*>(keyButtons_.front());
    first->SetFocus();
}

void LauncherFrame::ClosePage(bool apply) {
    const int page = book_->GetSelection();
    if (page == PAGE_MAIN) return;
    if (!apply) {
        ShowOptions(before_);
    } else {
        if (page == PAGE_KEYS) {
            bindings_ = edited_;
            keys::Save(bindings_);
        }
        Save();
    }
    book_->ChangeSelection(PAGE_MAIN);
    FitPage();
    for (int id : SETTINGS_ITEMS) GetMenuBar()->Enable(id, true);
    SetDefaultItem(play_);
    play_->SetFocus();
}

void LauncherFrame::ChangeKey(int action) {
    const wxString label = keys::ACTIONS[action].label;
    const int key = keys::AskKey(this, label);
    if (key < 0 || key == edited_[action]) return;
    if (key != 0) {
        for (int other = 0; other < keys::ACTION_COUNT; ++other) {
            if (other == action || edited_[other] != key) continue;
            const wxString question = wxString::Format(
                "%s is already the key for %s.\n\nUse it for %s instead? %s will have no key.", keys::Name(key),
                keys::ACTIONS[other].label, label, keys::ACTIONS[other].label);
            if (wxMessageBox(question, "Key bindings", wxYES_NO | wxICON_QUESTION, this) != wxYES) return;
            edited_[other] = 0;
        }
    }
    edited_[action] = key;
    ShowEditedKeys();
}

void LauncherFrame::Preferences() {
    wxDialog dialog(this, wxID_ANY, "Preferences");
    auto* all = new wxBoxSizer(wxVERTICAL);
    auto* topmost = new wxCheckBox(&dialog, wxID_ANY, "Always on &top");
    topmost->SetValue(topmost_);
    topmost->SetToolTip("Keep the launcher above other windows.");
    all->Add(topmost, 0, wxALL, dialog.FromDIP(12));
    all->Add(dialog.CreateStdDialogButtonSizer(wxOK | wxCANCEL), 0, wxEXPAND | wxLEFT | wxRIGHT | wxBOTTOM,
             dialog.FromDIP(12));
    dialog.SetSizerAndFit(all);
    dialog.SetMinSize(wxSize(dialog.FromDIP(300), -1));
    dialog.Fit();
    dialog.CentreOnParent();
    topmost->SetFocus();
    if (dialog.ShowModal() != wxID_OK) return;
    if (topmost->GetValue() != topmost_) SetTopmost(topmost->GetValue());
}

void LauncherFrame::SetTopmost(bool on) {
    topmost_ = on;
    const long style = GetWindowStyleFlag();
    SetWindowStyleFlag(on ? style | wxSTAY_ON_TOP : style & ~wxSTAY_ON_TOP);
    settings::SetInt("Preferences", "AlwaysOnTop", on ? 1 : 0);
}

void LauncherFrame::UpdateState() {
    const wxString dir = folder_->GetValue(), program = program_->GetValue();
    game_ = ReadGameFolder(dir);
    const bool haveProgram = wxFileName::FileExists(program);

    wxString note;
    if (!game_.missing.empty())
        note = wxString::Format("This folder needs the game's files: %s is missing.", game_.missing);
    else if (!haveProgram)
        note = wxString::Format("%s isn't there.", wxFileName(program).GetFullName());
    else
        note = wxString::Format("Found Street Rod 2, %s.", SavesText(game_.saves));
    const bool ok = haveProgram && game_.missing.empty();
    statusIcon_->Show(!ok);
    statusNote_->SetLabel(note);
    statusNote_->Wrap(FromDIP(STATUS_WIDTH));  // a long one wraps instead of widening the window
    play_->Enable(ok);
    play_->GetParent()->Layout();
    if (book_->GetSelection() == PAGE_MAIN) FitPage();
}

void LauncherFrame::BrowseFolder() {
    wxDirDialog dialog(this, "Choose the folder with the game's files", folder_->GetValue(),
                       wxDD_DEFAULT_STYLE | wxDD_DIR_MUST_EXIST);
    if (dialog.ShowModal() == wxID_OK) folder_->SetValue(dialog.GetPath());  // raises wxEVT_TEXT
}

void LauncherFrame::BrowseProgram() {
    wxFileName current(program_->GetValue());
#ifdef __WXMSW__
    const char* const filter = "Programs (*.exe)|*.exe|All files (*.*)|*.*";
#else
    const char* const filter = "All files|*";
#endif
    wxFileDialog dialog(this, "Choose sr2port", current.GetPath(), current.GetFullName(), filter,
                        wxFD_OPEN | wxFD_FILE_MUST_EXIST);
    if (dialog.ShowModal() == wxID_OK) program_->SetValue(dialog.GetPath());  // raises wxEVT_TEXT
}

GameOptions LauncherFrame::EditedOptions() const {
    GameOptions o;
    o.program = wxFileName(program_->GetValue()).GetFullPath();
    o.gameDir = wxFileName(folder_->GetValue()).GetFullPath();
    o.graphics = static_cast<Graphics>(graphics_->GetSelection());
    o.sound = speaker_->GetValue() ? Sound::Normal : Sound::AdLib;
    o.demo = demo_->GetValue();
    o.noMouse = noMouse_->GetValue();
    o.noUemem = noUemem_->GetValue();
    o.scale = scale_->GetSelection() + MIN_SCALE;
    o.fullscreen = fullscreen_->GetValue();
    o.keys = keys::Argument(bindings_);
    return o;
}

void LauncherFrame::ShowOptions(const GameOptions& o) {
    graphics_->SetSelection(static_cast<int>(o.graphics));
    (o.sound == Sound::Normal ? speaker_ : adlib_)->SetValue(true);
    demo_->SetValue(o.demo);
    noMouse_->SetValue(o.noMouse);
    noUemem_->SetValue(o.noUemem);
    scale_->SetSelection(o.scale - MIN_SCALE);
    fullscreen_->SetValue(o.fullscreen);
}

void LauncherFrame::Play() {
    Save();
    const GameOptions options = EditedOptions();
    wxString error;
    if (!LaunchGame(options, error)) wxMessageBox(error, APP_TITLE, wxOK | wxICON_ERROR, this);
}

void LauncherFrame::Save() {
    // A folder or program left at its default is stored empty, so it follows the launcher if it moves.
    const wxString dir = folder_->GetValue(), program = program_->GetValue();
    settings::SetString(SECTION, "GameFolder",
                        wxFileName(dir).SameAs(wxFileName(DefaultGameDir())) ? wxString() : dir);
    settings::SetString(SECTION, "Program",
                        wxFileName(program).SameAs(wxFileName(DefaultProgram())) ? wxString() : program);
    settings::SetInt(SECTION, "Graphics", graphics_->GetSelection());
    settings::SetInt(SECTION, "Sound", speaker_->GetValue() ? 1 : 0);
    settings::SetInt(SECTION, "Demo", demo_->GetValue() ? 1 : 0);
    settings::SetInt(SECTION, "NoMouse", noMouse_->GetValue() ? 1 : 0);
    settings::SetInt(SECTION, "NoUemem", noUemem_->GetValue() ? 1 : 0);
    settings::SetInt(SECTION, "Scale", scale_->GetSelection() + MIN_SCALE);
    settings::SetInt(SECTION, "Fullscreen", fullscreen_->GetValue() ? 1 : 0);
    settings::SaveWindowPosition(SECTION, this);
}

void LauncherFrame::About() {
    const wxString title = wxString("About ") + APP_TITLE;
    const wxString heading = wxString(APP_TITLE) + " " + APP_VERSION_TEXT;
    const wxString blurb = "Starts sr2port, the SDL3 port of Street Rod 2: The Next Generation (California Dreams, 1991).";
#ifdef __WXMSW__
    // The Windows task dialog.
    const wxString content = wxString::Format(
        "%s\n\n"
        "Author: Krzysztof Kania\n"
        "Website: <a href=\"%s\">kkania.com</a>\n"
        "Support: <a href=\"%s\">buymeacoffee.com/krzysztofkania</a>",
        blurb, WEBSITE, SUPPORT);
    wxIcon icon;
    icon.CopyFromBitmap(AppBitmap(FromDIP(32)));
    TASKDIALOGCONFIG dialog{};
    dialog.cbSize = sizeof dialog;
    dialog.hwndParent = static_cast<HWND>(GetHWND());
    dialog.dwFlags = TDF_ENABLE_HYPERLINKS | TDF_USE_HICON_MAIN | TDF_ALLOW_DIALOG_CANCELLATION |
                     TDF_POSITION_RELATIVE_TO_WINDOW;
    dialog.dwCommonButtons = TDCBF_OK_BUTTON;
    dialog.pszWindowTitle = title.wc_str();
    dialog.hMainIcon = static_cast<HICON>(icon.GetHICON());
    dialog.pszMainInstruction = heading.wc_str();
    dialog.pszContent = content.wc_str();
    dialog.pfCallback = AboutCallback;
    TaskDialogIndirect(&dialog, nullptr, nullptr, nullptr);
#else
    wxDialog dialog(this, wxID_ANY, title);
    auto* body = new wxBoxSizer(wxHORIZONTAL);
    body->Add(new wxStaticBitmap(&dialog, wxID_ANY, AppBitmap(dialog.FromDIP(48))), 0, wxALL, dialog.FromDIP(12));

    auto* text = new wxBoxSizer(wxVERTICAL);
    auto* headingText = new wxStaticText(&dialog, wxID_ANY, heading);
    headingText->SetFont(dialog.GetFont().Bold().Scaled(1.3f));
    text->Add(headingText, 0, wxBOTTOM, dialog.FromDIP(8));
    text->Add(new wxStaticText(&dialog, wxID_ANY, blurb), 0, wxBOTTOM, dialog.FromDIP(12));
    text->Add(new wxStaticText(&dialog, wxID_ANY, "Author: Krzysztof Kania"));
    AddLink(&dialog, text, "Website:", "kkania.com", WEBSITE);
    AddLink(&dialog, text, "Support:", "buymeacoffee.com/krzysztofkania", SUPPORT);
    body->Add(text, 1, wxTOP | wxRIGHT | wxBOTTOM, dialog.FromDIP(12));

    auto* all = new wxBoxSizer(wxVERTICAL);
    all->Add(body, 1, wxEXPAND);
    all->Add(dialog.CreateStdDialogButtonSizer(wxOK), 0, wxEXPAND | wxALL, dialog.FromDIP(8));
    dialog.SetSizerAndFit(all);
    dialog.CentreOnParent();
    dialog.ShowModal();
#endif
}
