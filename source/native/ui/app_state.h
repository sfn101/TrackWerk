#pragma once

// Everything the screens draw from that is not the project: cursors, the screen that is up, which
// items are being looked at, the playheads read each frame.
// ⚠️ The draw path takes this struct and nothing else; a new screen adds its fields here.

#include "songcore/loudness.h"
#include "screen.h"
#include "table-lanes.h"
#include "songcore/model.h"
#include "theme.h"
#include "ui/theme_dx.h"
#include "audio_capture.h"
#include "live_resample_state.h"
#include "drumlab.h"
#include "ui/harmony.h"
#include "source_sampler.h"
#include "sample_granular_state.h"
#include "studio_synth_picker.h"
#include "ui/fm_library.h"
#include "ui/perform.h"
#include "studio_workspace.h"
#include "ui/folder_config.h"
#include "ui/fx_helper.h"
#include "ui/instrument_picker.h"
#include "ui/map_picker.h"
#include "ui/modules/audio_drivers.h"
#include "ui/modules/extra_synths.h"
#include "ui/modules/trash_box.h"
#include "ui/modules/confirm_dialog.h"
#include "ui/modules/effects_editor.h"
#include "ui/modules/eq_editor.h"
#include "ui/modules/file_browser.h"
#include "ui/modules/phrase_editor.h"
#include "ui/modules/qwerty_keyboard.h"
#include "ui/modules/render_dialog.h"
#include "ui/modules/sample_editor.h"
#include "ui/modules/midi_settings.h"   // AudioLoad
#include "ui/modules/theme_editor.h"
#include "ui/modules/settings_editor.h"
#include "ui/modules/strip_views.h"
#include "ui/first_beat.h"
#include "ui/platform_caps.h"
#include "ui/theme_picker_dx.h"
#include "ui/playhead.h"
#include "ui/selection.h"
#include "ui/local_sample_range.h"

#include "songcore/midi_in.h"    // IMidiIn
#include "songcore/midi_out.h"   // IMidiOut

#include <array>
#include <cstdint>
#include <optional>
#include <string>
#include <vector>

namespace pt::ui {

class Clipboard;   // only pointed at, for the readout

struct StudioSynthSound {
    songcore::Instrument draft;
    int model;
    int variation;
    int harmonics;
    int timbre;
    int morph;
    bool custom;
};

struct StudioSynthCompare {
    std::optional<StudioSynthSound> alternate;
    bool focused = false;
    bool listeningToA = false;
};

// TRACK RACK: a mixer track's two effect slots in a box over MIXER (specs/track-inserts.md).
struct TrackRackLayer {
    bool isOpen = false;
    int  track = 0, slot = 0, row = 0;
    // DUCK's question: which track, which style.
    bool duck = false;
    int  duckRow = 0, duckTrack = 1, duckStyle = 0;
    // From the engine while it plays: what TK1-TK4 hold (a bit and a value each), and how far COMP turns down, in dB.
    uint32_t held = 0;
    std::array<uint8_t, 4> heldAt{};
    std::array<float, 2> reduction{};
};

struct AppState {
    // The global AUDIO DRIVERS overlay (L1 + R1); the shell fills its list every frame.
    AudioDriversState audioDrivers;
    ExtraSynthsState extraSynths;
    CaptureBackend* captureBackend=nullptr;
    CaptureView capture;
    LiveResampleView resampleView;
    DrumLabState drumLab;
    HarmonyState harmony;
    SourceSamplerState sourceSampler;
    SampleGranularUIState sampleGranular;
    LocalSampleRangeState localSampleRange;
    std::string sourceImportedFor, sourceImportedPath;
    bool pendingSampleEditor=false;
    bool pendingStudioPresetBrowser=false;
    float splashProgress=-1.f;
    uint64_t splashStarted=0;
    int splashSkipButton=-1;
    // The attract screen (ui/demo_fx.h): a demo after a few idle minutes; any key ends it.
    bool attractActive=false;
    // SELECT + START on a tracker screen: the full-screen show view for a stage or a projector
    // (ui/demo_fx.h). START plays and stops; B or SELECT + START leaves; nothing else edits.
    bool showActive=false;
    uint64_t attractStarted=0;
    std::string m8PendingJson,m8PendingPath,m8PendingReport;
    // The damaged song the REPAIR_SONG box asks about (LOAD only; RESUME reads the autosave).
    std::string repairPendingPath;
    // A typed-name save waiting on SAVE_OVERWRITE's answer: A saves it, B opens the keyboard on a
    // -COPY name (specs/save-under-new-name.md). Kept here because the keyboard is gone by then.
    struct PendingSave { QwertyContext context = QwertyContext::PROJECT_SAVE_AS; std::string dir, text; };
    PendingSave pendingSave;
    TrashBoxState trashBox;
    std::vector<std::string> unusedFiles;   // what COMPACT > FILES asked about
    int  loopBars = 4;                      // Studio > RECORD > LOOP RENDER
    bool pendingLoopRender = false;         // the dispatcher runs it (it can paint progress)
    bool presetInclude = false;   // the last SAVE PRESET chose a .ptiz (preset-bundles.md)
    // A repaired song from LOAD that has not been saved yet: its file on disk is still the damaged
    // one, so the first SAVE asks before writing over it.
    bool repairedUnsaved = false;
    std::string studioMessage;
    bool studioOpen=false, studioHelp=false;
    int studioHelpTopic=0, studioHelpPage=0;
    uint16_t studioHelpHeldButtons=0;  // Consume releases of buttons used under modal help.
    int studioTab=0, studioRow=0, studioModel=0, studioVariation=0, studioEffectPreset=0, studioMasterPreset=0, studioPunch=1;
    uint16_t studioTabNavHeld=0;  // One global tab move per held B+horizontal gesture.
    bool studioAppearanceSettings=false;
    int studioAppearanceReturnTab=0;
    int studioFxUserSlot=0, studioMasterUserSlot=0;
    int studioHarmonics=89, studioTimbre=107, studioMorph=128;
    bool studioSynthCustom=false;
    bool studioConfirm=false, studioAUsed=false, studioBUsed=false;
    // L (bit 0) / R (bit 1) went down with nothing else held and nothing pressed since: only then is
    // its release a page's own shoulder action (Drumlab bar, Sources sort, Harmony lock).
    uint8_t studioShoulderSolo=0;
    bool studioShortcutRelease=false, studioAuditionHeld=false, studioLiveBound=false;
    StudioWorkspaceState studioWorkspace;
    uint16_t studioInputSuppress = 0;  // Held buttons consumed by a Studio modal or screen transition.
    uint16_t studioPunchBankHeld = 0;  // A single shoulder tap changes bank on release.
    int studioSynthPage=0, studioSynthInstrument=-1, studioSynthColumn=0;
    // The SYNTH page of the new look (ui/studio_sheet.h): simple or advanced, the pages and tabs it shows, where
    // B returns to, and the column the cursor came along.
    // `draft`: a synth was chosen for a slot that holds a sample, so the page shows it and not the sample's rack.
    struct StudioPlace { bool advanced=false, draft=false; int top=0, low=0, tab=0, part=0, backPage=0, backRow=3, x=0; };
    StudioPlace studioPlace;
    std::string studioBoundUri;
    songcore::Instrument studioDraft;
    PerformState perform;  // PERFORM's cursor and the engine values it shows
    FmLibrary fmLibrary;   // FM SYSEX banks: scanned when the Studio first needs them
    // The sound browser's factory pack, each category read the first time it is shown; and the tab
    // and rows the browser left off at, so it reopens there (session only).
    SoundLibrary soundLibrary;
    SoundTab soundLastTab = SoundTab::MODEL;
    std::array<int, kSoundTabCount> soundLastRows{};
    StudioSynthPickerState studioSynthPicker;
    StudioSynthCompare studioSynthCompare;
    // ⚠️ The one Project the host owns, edited in place (`host.edit_project()`) — never a copy.
    songcore::Project* project = nullptr;

    // ── Navigation ───────────────────────────────────────────────────────────────────────────────
    ScreenType currentScreen = ScreenType::SONG;

    // The grid column a shared screen (PROJECT / MIXER / EFFECTS) was entered from, for R+UP back.
    int previousColumn = 2;

    // INSTRUMENT reached from the pool: R+LEFT goes back to the pool, not PHRASE.
    bool instrumentFromPool = false;
    // INSTRUMENT reached with Drumlab's L+A: a B tap reopens Drumlab. Forgotten once you go
    // anywhere but INSTRUMENT and the screens it opens (browser, sample editor, MODS).
    bool instrumentFromDrumlab = false;

    // SONG / CHAIN / PHRASE share this cursor; on SONG `cursorColumn` is the track, 1..8.
    int cursorRow    = 0;
    int cursorColumn = 1;

    int tableCursorRow    = 0;
    int tableCursorColumn = 1;  // starts on transpose
    int grooveCursorRow   = 0;
    // GROOVE: the tick grid and the side panel keep separate rows, so the swing readout stays on the
    // tick cursor while QNT is set. `grooveCursorColumn` says which has the cursor.
    int grooveCursorColumn = 1;
    int groovePanelRow     = 0;
    int groovePanelColumn  = 0;  // the SAVE/LOAD row only
    // How A+DPAD edits a groove step. Never saved; OFF at start and on project load.
    int grooveQuantize     = 0;
    int scaleCursorRow    = 0;
    // SCALE's NAME row only; selection and clipboard see one column of degrees.
    int scaleCursorColumn = 0;
    int chordCursorRow    = 0;
    int chordCursorColumn = 0;   // CHORD's NAME row only
    int chordVoicing      = 0;   // the VOICING row: how START lays the chord out. Never saved
    int chordCleared      = 7;   // the last note A+B cleared, which A on a `--` row brings back
    int chordSound        = 0;   // CHORD's SOUND row: a built-in sound (pt::CHORD_SOUND_NAMES), or INST after them
    int chordKeyCursor    = 0;   // CHORD's KEYS row: which key, +0..+36 above the root

    // Walks the row table in ui/instrument_row_layout.h.
    int instrumentCursorRow    = 0;
    int instrumentCursorColumn = 1;

    // INST.POOL: the row is `currentInstrument` itself.
    int poolCursorColumn = 0;

    // MODS: four slots as two pairs; the slot is `pair * 2 + side`.
    int modCursorRow  = 0;
    int modCursorPair = 0;  // 0 = MOD1+MOD2, 1 = MOD3+MOD4
    int modCursorSide = 0;  // 0 = left, 1 = right

    // MIXER: not a grid (ui/mixer_cell_layout.h).
    int mixerCursorColumn = 0;  // 0..7 = tracks, 8 = master
    int mixerMasterRow    = 0;  // 0 = volumes, 1 = sends / EQ, 2 = OTT|DUST, 3 = LIM, 4-5 = track slots

    // EFFECTS: a row is one cell (ui/effects_row_layout.h).
    int effectsCursorRow = 0;

    // The shared cursor on leaving each of its three screens — their column counts differ.
    int songCursorRow = 0,   songCursorColumn = 1;
    int chainCursorRow = 0,  chainCursorColumn = 1;
    int phraseCursorRow = 0, phraseCursorColumn = 1;

    // PROJECT: column 0 is the label (ui/settings_row_layout.h).
    int projectCursorRow    = 0;
    int projectCursorColumn = 1;

    int midiCursorRow    = 0;
    int midiCursorColumn = 1;

    // MIDI MAPPING: one row per mapping plus ADD; clamped on the way in and after every edit.
    int midiMapCursorRow    = 0;
    int midiMapCursorColumn = 1;

    // SETTINGS: the row is a SettingsRow (its number), not a position in the filtered list.
    int settingsCursorRow    = 0;
    int settingsCursorColumn = 1;

    // SONG's first visible row, 0..240 (16 of 256 shown).
    int songScrollPosition = 0;

    // Which slot of each pool is being edited.
    int currentPhrase     = 0;
    PhraseOverview phraseOverview = PhraseOverview::AUDIO;
    // The other screens whose top strip shows its own view, a bit per ScreenType. Never saved.
    uint32_t stripViews = 0;
    // What INSTRUMENT's and MODS' views show, read back by EngineFeed only while they are up.
    std::vector<float> stripWave;
    int    stripFrames   = 0;
    float  stripPosition = -1.f;
    ModDot stripMod;
    int currentChain      = 0;
    int currentInstrument = 0;
    int currentTable      = 0;
    int currentGroove     = 0;
    int currentScale      = 0;   // which of the 16 slots the SCALE screen is showing, 0-15
    int currentChord      = 0;   // which of the song's 64 chords the CHORD screen is showing

    // ── Playback, read back each frame ───────────────────────────────────────────────────────────
    // One playhead per track, each independent (ui/playhead.h).
    bool          isPlaying    = false;
    bool          fillHeld     = false;   // L+START held in play: FILL
    TrackPlayhead playheads[8] = {};

    // ── LIVE mode — never saved ──────────────────────────────────────────────────────────────────
    // ⚠️ A readback of the sequencer's mode; input asks the host, never this.
    bool     liveMode     = false;
    LiveQueue liveQueue[8] = {};

    // The queue markers' blink phase, 0..999 ms — handed in so a headless screenshot is repeatable.
    int blinkPhaseMs = 0;
    // The clock of the Scene animations (ui/scene_animation.h), ms; set by the shell each frame.
    uint64_t animationMs = 0;
    // The navigation map's arrival banner shows until this time (same clock); 0 = none.
    uint64_t navBannerUntilMs = 0;
    uint64_t vizNameUntilMs   = 0;   // VI: the style's name fades in after A+LEFT/RIGHT, until then

    // The TABLE row a voice is on, per FX column (−1 = not running). Read off the voice: a table runs
    // on its own clock, each column separately (ui/engine_feed.h).
    int tablePlaybackRows[TABLE_LANES] = {-1, -1, -1};

    // What each track is sounding, from the engine's voices (the note monitor).
    songcore::Note trackNotes[8] = {};

    // The SoundFont preset of `currentInstrument`, read from the engine once a frame.
    std::string sfPresetName  = "---";
    int         sfPresetCount = 0;
    int         sfPresetIndex = 0;

    // ── The visualizer: filled once a frame; null is silence ─────────────────────────────────────
    const float* waveform       = nullptr;  // WAVEFORM_SIZE master samples
    bool         canvasTouchActive = false;
    uint64_t     canvasFinger      = 0;       // which finger it is: a second finger or a palm does not move the dot   // a finger that went down on the XY pad is dragging it (touch screens)
    uint32_t     lyricNotes     = 0;        // notes the current instrument has started since PLAY (FROGGY's karaoke display)
    const float* trackWaveforms = nullptr;  // TRACK_WAVEFORM_COUNT × WAVEFORM_SIZE, flat (OCTA)
    const float* spectrum       = nullptr;  // NUM_BARS magnitudes (SPECTRUM modes)

    // Bit N set once track N has had a note scheduled this phrase.
    int  trackMask         = 0;
    // The preview lane had audio last block (OCTA lights its scope only while stopped).
    bool previewLaneActive = false;

    // ── The MIXER's meters ───────────────────────────────────────────────────────────────────────
    // Read only while MIXER is up, every 60 ms: the read takes a mutex the audio callback also takes.
    // The peak hold counts `peaksVersion`, not frames.
    float    trackPeaks[16] = {};   // L/R per track
    float    masterPeaks[2] = {};
    // What synth commands hold on the Studio's synth while it plays: a bit per control (macros A-C, then knobs 1-16)
    // and its command value now.
    uint32_t studioHeld = 0;
    std::array<uint8_t, 19> studioHeldAt{};
    uint32_t studioRackHeld = 0;   // the same for RK1-RK4, a bit per rack slot
    std::array<uint8_t, 4> studioRackHeldAt{};
    songcore::LoudnessReading loudness;   // MIXER: LUFS and true peak since playback started
    float    masterMaximum[2] = {};  // post-master output since clearing
    float    limiterInputMaximum = 0.0f;
    float    sendPeaks[4]   = {};   // revL, revR, delL, delR
    unsigned peaksVersion   = 0;

    Selection selection{};

    bool selection_mode() const { return selection.active; }
    bool is_cell_selected(int row, int column) const {
        return selection.is_cell_selected(row, column);
    }

    // What L+R clears first — whichever was touched last; one thing per press. FX_OFF is the open
    // phrase's or table's switched-off commands.
    enum class Clearable { NONE, SELECTION, MUTE, FX_OFF };
    Clearable lastClearable = Clearable::NONE;

    // The dispatcher's clipboard, for the readout; null with no input layer.
    const Clipboard* clipboard = nullptr;

    FxHelperState fxHelper{};     // ui/fx_helper.h
    MapPickerState mapPicker{};   // ui/map_picker.h
    InstrumentPickerState instrumentPicker{};   // ui/instrument_picker.h

    FileBrowserState fileBrowser{};

    // What A does with the picked file.
    enum class BrowserPurpose {
        LOAD_SOURCE,        // unified instrument sources: audio, .pti, .sf2/.sf3 or Studio
        LOAD_PRESET,        // a .pti into the current instrument slot
        LOAD_SAMPLE_EDITOR, // a .wav into the slot the SAMPLE EDITOR is open on — and back to it
        LOAD_PROJECT,       // a .twx — the whole document (PROJECT's LOAD)
        LOAD_THEME,         // a .ptt — and back into the THEME EDITOR that raised the browser
        LOAD_SCALE,         // a .pts into the slot the SCALE screen is showing
        LOAD_GROOVE,        // a .ptg into the slot the GROOVE screen is showing
        LOAD_REVERB,        // a .ptr into EFFECTS' reverb section
        LOAD_DELAY,         // a .ptd into EFFECTS' delay section
        LOAD_STUDIO_FX,     // a .ptfx into the independent Studio FX group
        LOAD_STUDIO_MASTER, // a .ptmaster into the independent mastering group
        LOAD_GRANULAR_SAMPLE, // audio, with existing long-WAV Crop support
        LOAD_GRANULAR_PRESET, // .ptgrain settings or explicit relative sample patch
        LOAD_CHORD,           // a .ptc into the chord the CHORD screen is showing
        LOAD_HARMONY_CHORD    // a .ptc into bank 3 or 4 for Studio's Harmony — and back to it
    };
    BrowserPurpose browserPurpose = BrowserPurpose::LOAD_SOURCE;

    // The screen the browser (or a full-screen overlay) returns to; every overlay open writes it.
    ScreenType previousScreen = ScreenType::PROJECT;

    // Where B goes from SETTINGS. ⚠️ Not `previousScreen`, which every browser open moves.
    // Only PROJECT → SYSTEM writes it.
    ScreenType settingsReturnScreen = ScreenType::PROJECT;

    ScreenType midiReturnScreen = ScreenType::PROJECT;   // the same for MIDI…
    ScreenType midiMapReturnScreen = ScreenType::MIDI;   // …and the mapping list

    // ── MIDI ─────────────────────────────────────────────────────────────────────────────────────
    // The output port; null with no backend, and every use is guarded.
    songcore::IMidiOut* midiOut = nullptr;

    // The port list after "OFF" and "AUTO", rebuilt on every entry to the screen (hot-plug).
    std::vector<std::string> midiDeviceNames{"OFF", "AUTO"};
    int                      midiDeviceIndex = 0;
    // The device actually open, "" for none — under AUTO it differs from the setting.
    std::string              midiOutOpenName;

    // The input port and its own list; may be null, every use guarded.
    songcore::IMidiIn*       midiIn = nullptr;
    std::vector<std::string> midiInDeviceNames{"OFF", "AUTO"};
    int                      midiInDeviceIndex = 0;
    std::string              midiInOpenName;

    // "PANIC SENT", "TEST SENT", "NO PORT".
    std::string midiStatusText;

    // The audio output latency in ms, for OFFSET's AUTO. Set by the shell, never saved.
    int midiAutoOffsetMs = 0;

    // The channel of the last CC in, or −1. Copied in `set_now`: the MIDI screen is built in two places.
    int midiInCcChannel = -1;

    // The tempo of an incoming MIDI clock, 0 while none arrives. Copied in `set_now`.
    double midiClockBpm = 0.0;

    // The audio callback's cost, copied in `set_now`.
    AudioLoad audioLoad{};

    QwertyKeyboardState qwerty{};

    // The sample editor's session, from open to close: selection, transients, pending pitch, the
    // waveform's min/max pairs. The audio itself is in the engine.
    SampleEditorState sampleEditor{};

    // One state for every confirm (ui/modules/confirm_dialog.h).
    ConfirmDialogState confirm{};

    // ── A load in flight — a strip across the top, never a modal (ui/modules/loading_strip.h) ──
    struct LoadingState {
        bool running = false;   // owns every button from the first moment
        bool shown = false;     // has outlasted LOADING_DELAY_MS, so the strip is up
        // 0..1, or < 0 when the file states no total (load_progress.h).
        float progress = -1.0f;
        std::string detail{};   // the file's or the project's name
        // Since the load opened; the only moving part without a percentage, so a hang looks different.
        int elapsedMs = 0;
        bool cancelRequested = false;   // B; the engine unwinds on the tick's return
    };
    LoadingState loading{};

    // ── The EQ editor: owns the D-pad, A, B and SELECT; START passes through ─────────────────────
    // ⚠️ `eq.caller` is captured on open: B+LEFT/RIGHT writes the new slot back into the cell that asked.
    EqEditorState eq{};

    // The spectrum of what the open EQ sits on (master, a send's input or an instrument — `eq.caller`
    // picks). Not the visualizer's `spectrum`, which is always the master.
    const float* eqSpectrum      = nullptr;
    int          eqSpectrumCount = 0;

    // The device rate, so the curve plots at the rate the bands were built at.
    int          eqSampleRate    = 44100;

    // ── The send editor: the reverb's or delay's cells in a box; START passes through ────────────
    // ⚠️ It stays open under the browser its LOAD raises and under its EQ editor — ask
    // `send_editor_up` / `send_editor_drawn`, not `isOpen`.
    SendEditorState sendEditor{};
    TrackRackLayer trackRack{};

    // The theme editor, over SETTINGS; START passes through, so the scope colours can be set against
    // a moving wave. Edits the live Theme. ⚠️ It stays open under the browser its LOAD raises — ask
    // `theme_editor_up`, not `isOpen`.
    ThemeEditorState themeEditor{};
    int scenePicker = -1;
    ThemePickerState themePicker{};   // SETTINGS > THEME opens this; it leads to the editor above

    // ── SETTINGS: what the screen edits, and what settings.json holds ────────────────────────────
    // `insertBefore` is read when the keyboard opens, so flipping it mid-word changes nothing.
    SettingsValues settings{};

    // ⚠️ No `settingsDirty` flag on purpose: the theme editor writes `theme` directly, so a flag loses
    // changes. The exit compares the bytes on disk instead (ui/settings_store.h).

    // What this platform can do — and so which SETTINGS rows and PROJECT actions exist.
    PlatformCaps caps{};

    // The DEVICE rows' value names, known only to the platform; empty where the rows are not drawn.
    std::string layoutText{};
    std::string skinText{};
    std::string overlayText = "OFF";
    std::string audioOutText = "SYSTEM";   // the output playing now (SETTINGS > AUDIO OUT)
    std::string latencyText = "-";         // SETTINGS > LATENCY, from latency_text()
    bool scalingFallback = false;          // SETTINGS > SCALING: SHARP fell back to BILINEAR
    std::string appVersion{};              // empty in the tools

    // Sample + SoundFont PCM the engine holds (USED RAM).
    int64_t sampleRamBytes = 0;

    // The machine's free memory (FREE RAM); 0 = unknown.
    int64_t freeRamBytes = 0;

    // ── "Last edited": where A,A searches from, and the defaults an insert takes ─────────────────
    int           lastEditedPhrase     = 0;
    int           lastEditedChain      = 0;
    int           lastEditedTable      = 0;
    int           lastEditedInstrument = 0;
    int           lastEditedTranspose  = 0;
    songcore::Note lastEditedNote      = songcore::Note::C4();
    int           lastEditedVolume     = 0x7F;
    // The FX command last entered on PHRASE or TABLE, as a code, with its value.
    int           lastEditedFxType     = 0;
    int           lastEditedFxValue    = 0;

    // A is down. While it is, a CHD value under the cursor names its chord in the status line's place.
    bool aHeld = false;

    // "SAVED", "NO FREE PHRASES"… over the visualizer header on every screen.
    std::string statusMessage{};
    bool        statusSuccess = true;

    // Quick actions and the detailed guide are two views of the same contextual modal.
    bool helpOpen = false;
    bool helpFull = false;
    int  helpScroll = 0;   // rows the full help is scrolled down (phase B2); reset when it opens

    // EXPORT renders synchronously with the audio paused; the frame is repainted from the progress.
    bool  isRendering    = false;
    float renderProgress = 0.0f;

    // COLLECT copies synchronously too; its percentage is repainted the same way.
    bool  isCollecting    = false;
    int   collectChoice   = 0;       // COLLECT's last answer, FOLDER or ZIP, while the app runs
    float collectProgress = 0.0f;

    // Which rows go into the file (ui/modules/render_dialog.h).
    RenderDialogState renderDialog{};

    // Unsaved work: bumped only by `mark_modified`; SAVE / LOAD / NEW align the two.
    int projectVersion      = 0;
    int savedProjectVersion = 0;

    bool project_dirty() const { return projectVersion != savedProjectVersion; }

    // The .twx this project came from or was last saved to; empty until it has one.
    std::string projectPath{};
    // Every completed project load (load_project_done); the First beat tutorial watches it.
    int projectLoads = 0;
    // The optional guided first beat (ui/first_beat.h).
    FirstBeat firstBeat;

    // Set by EXIT; the shell's frame loop leaves.
    bool shouldQuit = false;

    Theme theme = theme_default();

    // config.json's browse folders — debug builds only; empty means the built-in ones.
    FolderConfig folderConfig{};
};

// Does the send editor hold the buttons? Not under the file browser its LOAD raises.
inline bool send_editor_up(const AppState& s) {
    return s.sendEditor.isOpen && s.currentScreen != ScreenType::FILE_BROWSER;
}

// …and is its box drawn? Not under the EQ editor its INP EQ raises.
inline bool send_editor_drawn(const AppState& s) { return send_editor_up(s) && !s.eq.isOpen; }

// Does the theme editor hold the buttons and the screen? Not under the file browser its LOAD raises.
inline bool theme_editor_up(const AppState& s) {
    return (s.themeEditor.isOpen || s.themePicker.isOpen) && s.currentScreen != ScreenType::FILE_BROWSER;
}

inline bool stretch_editor_up(const AppState& s) {
    return s.currentScreen == ScreenType::SAMPLE_EDITOR && s.sampleEditor.stretchOpen;
}

// Is a modal up that dims the whole canvas? The shell then dims the letterbox bars too.
// The EQ and theme editors replace the module and leave the frame bright, so they are not here.
inline bool modal_backdrop_active(const AppState& s) {
    // A load is not here: its strip dims nothing.
    return s.qwerty.isOpen || s.confirm.is_open() || s.fxHelper.isOpen || s.mapPicker.isOpen || s.instrumentPicker.isOpen ||
           s.helpOpen || s.helpFull || s.renderDialog.isOpen || send_editor_drawn(s) || s.trackRack.isOpen ||
           stretch_editor_up(s) || s.audioDrivers.isOpen || s.extraSynths.isOpen || s.trashBox.isOpen;
}

// Does a full-screen module own the frame (no furniture)? ⚠️ `draw` and `has_falling_meters` both ask
// here — if they disagreed, the redraw would pin at 60 Hz. The EQ editor over the sample editor
// brings the furniture back.
inline bool full_screen_module(const AppState& s) {
    return s.currentScreen == ScreenType::FILE_BROWSER ||
           (s.currentScreen == ScreenType::SAMPLE_EDITOR && !s.eq.isOpen);
}

// Is the screen's own top strip view up instead of AUDIO? PHRASE has `phraseOverview` instead.
// In the new look CHAIN starts on its own view, so there its bit means AUDIO.
inline bool strip_view_on(const AppState& s) {
    const bool first = s.currentScreen == ScreenType::CHAIN && s.settings.look != LOOK_OLD;
    return strip_view_screen(s.currentScreen) && (s.stripViews >> static_cast<int>(s.currentScreen) & 1u) != (first ? 1u : 0u);
}

// Keep `row` inside SONG's 16-row window.
inline void scroll_song_to_row(AppState& s, int row) {
    if (row < s.songScrollPosition)            s.songScrollPosition = row;
    else if (row >= s.songScrollPosition + 16) s.songScrollPosition = row - 15;
}

}  // namespace pt::ui
