// launcher.h -- the launcher window: choose the game folder, then Play. The Game settings menu shows, in
// the window's place, a page each for the original's own switches, the graphics (the game's window and the
// video menu), the sound, and the game's keys.
#pragma once

#include <wx/frame.h>

#include <vector>

#include "game.h"
#include "keys.h"

class wxButton;
class wxCheckBox;
class wxChoice;
class wxRadioBox;
class wxRadioButton;
class wxSimplebook;
class wxSizer;
class wxStaticBitmap;
class wxStaticText;
class wxTextCtrl;

extern const char* const APP_TITLE;

class LauncherFrame : public wxFrame {
public:
    LauncherFrame();

private:
    wxWindow* CreateMainPage(wxWindow* parent);
    wxWindow* CreateOptionsPage(wxWindow* parent);
    wxWindow* CreateGraphicsPage(wxWindow* parent);
    wxWindow* CreateSoundPage(wxWindow* parent);
    wxWindow* CreateKeysPage(wxWindow* parent);
    void SetPageSizer(wxWindow* page, const wxString& title, const wxString& info, wxSizer* body,
                      wxButton* defaults = nullptr);
    void CreateMenus();
#ifdef __WXMSW__
    WXLRESULT MSWWindowProc(WXUINT msg, WXWPARAM wParam, WXLPARAM lParam) override;
#endif
    // The window keeps one width (FitWidth) and takes the height of the page shown.
    int FitWidth(wxWindow* page) const;
    void FitPage();
    // A Game settings page in place of the main one, and back: Apply keeps and saves its settings,
    // Cancel puts back those it opened with.
    void OpenPage(int page);
    void ClosePage(bool apply);
    // Key bindings: a new key for action i, the buttons from edited_.
    void ChangeKey(int action);
    void ShowEditedKeys();
    void Preferences();
    void SetTopmost(bool on);

    // Checks the folder and the program again and enables Play and the controls to match.
    void UpdateState();
    // The options as the window shows them, and showing them.
    GameOptions EditedOptions() const;
    void ShowOptions(const GameOptions& o);
    void BrowseFolder();
    void BrowseProgram();
    void Play();
    void About();
    void Save();
    wxTextCtrl* folder_ = nullptr;
    wxTextCtrl* program_ = nullptr;
    wxStaticBitmap* statusIcon_ = nullptr;
    wxStaticText* statusNote_ = nullptr;
    wxRadioBox* graphics_ = nullptr;   // the video menu's choices
    wxRadioButton* adlib_ = nullptr;   // the sound options menu's choices
    wxRadioButton* speaker_ = nullptr;
    wxCheckBox* demo_ = nullptr;
    wxCheckBox* noMouse_ = nullptr;
    wxCheckBox* noUemem_ = nullptr;
    wxChoice* scale_ = nullptr;
    wxCheckBox* fullscreen_ = nullptr;
    wxButton* play_ = nullptr;

    // The Key bindings page: one button per action.
    std::vector<wxButton*> keyButtons_;
    keys::Bindings bindings_;  // saved
    keys::Bindings edited_;    // on the Key bindings page

    wxSimplebook* book_ = nullptr;
    GameOptions before_;  // the options when the open page was opened
    bool topmost_ = false;
    GameFolder game_;
    bool loading_ = true;  // no edits are recorded while the window is built
};
