#pragma once
#include "ui/app_state.h"
#include "ui/canvas.h"
#include "ui/buttons.h"
#include "songcore/host.h"
#include "audio-engine.h"
#include "ui/sample_granular_ui.h"
namespace pt::ui {
void draw_studio(Canvas&,const AppState&);
void open_studio_appearance(AppState&);
bool studio_poll_capture(AppState&,uint64_t now);
void studio_capture_refresh(AppState&,bool scanExternal=true);
void open_studio_capture(AppState&);
void studio_capture_edit(AppState&,int direction);
void studio_capture_select_internal(AppState&);
std::string studio_capture_status(const CaptureView&);
void studio_capture_action(AppState&,songcore::SongcoreHost&,AudioEngine&,FileSystem&);
bool studio_import_take(AppState&,songcore::SongcoreHost&,AudioEngine&,FileSystem&,
                        const std::string& sourcePath,std::string& importedPath,
                        const std::string& name,const std::string& folder);
std::string studio_value(const AppState&,int row);
std::string studio_label(const AppState&,int row);
int studio_rows(int tab);
std::string studio_model_about(int model);   // one line: what the synth is
std::string studio_engine_about(int model);   // one line: what this engine of a multi-engine synth is
void open_studio_synth(AppState&,const songcore::Instrument&);
bool studio_synth_live(const AppState&);
int studio_synth_page_count(const AppState&);
// `page` -1: the page the cursor is on.
std::string studio_synth_page_name(const AppState&,int page=-1);
int studio_synth_control_count(const AppState&,int page=-1);
int studio_synth_code(const AppState&);   // the code of the patch in the draft
// What a chord command does on this synth when it is not simply the notes, or nullptr.
const char* synth_chord_note(int code,const studio::SynthParams&);
int studio_synth_apply_row(const AppState&);
std::string studio_synth_control_label(const AppState&,int index,int page=-1);
std::string studio_synth_control_value(const AppState&,int index,int page=-1);
int studio_synth_control_level(const AppState&,int index,int page=-1);
// The big synths (studio/big_synth.h): the settings past the pages above come three to a page after them, page numbers
// from studio_synth_page_count on. Only the new look's ADVANCED view shows them.
int studio_synth_big_pages(const AppState&);   // the pages only ADVANCED reaches: a big synth's further settings, or the hidden knobs
int studio_synth_big_control(const AppState&,int index,int page=-1);   // the big synth's control behind a setting, or -1
int studio_synth_big_value(const AppState&,int control);               // its raw value as the sound plays it
// A on a part's name: flips an on/off control, or one bit of a control that holds several parts.
void studio_synth_part_toggle(AppState&,songcore::SongcoreHost&,AudioEngine&,int control,int bit);
std::string studio_synth_note_name(const AppState&);
void studio_synth_sync_target(AppState&);
// `fs`: where FM SYSEX looks for .syx banks; without it the banks found earlier are used.
void studio_synth_edit(AppState&,songcore::SongcoreHost&,AudioEngine&,int row,int direction,bool coarse,FileSystem* fs=nullptr);
bool studio_synth_apply(AppState&,songcore::SongcoreHost&,AudioEngine&);
bool studio_synth_compare(AppState&,songcore::SongcoreHost&,AudioEngine&);
// Back to the sound's own value (A + B on a setting of the new look).
void studio_synth_reset(AppState&,songcore::SongcoreHost&,AudioEngine&);
void studio_synth_audition(AppState&,songcore::SongcoreHost&,bool on);
void studio_synth_stop_audition(AppState&,songcore::SongcoreHost&);
void studio_synth_navigate(AppState&,Button direction);
bool studio_synth_xy_page(const AppState&);
// A finger on the canvas (640x480 design pixels) of the XY pad or the frog stage: phase 0 down, 1 move, 2 up. Dragging
// moves the dot and the sound follows. Returns true when the touch belongs to the pad (a drag that started on it
// continues anywhere). Only on the XY page of Studio > Synth; touch screens (Android, the desktop shell) only.
bool studio_touch_canvas(AppState&,songcore::SongcoreHost&,AudioEngine&,int canvasX,int canvasY,int phase,uint64_t finger=0);
bool studio_synth_frog_model(const AppState&);   // CROAKER and FROGGY: the stage is on the first page too
void studio_synth_xy_move(AppState&,songcore::SongcoreHost&,AudioEngine&,Button direction);
bool studio_button(const ButtonEvent&,AppState&,songcore::SongcoreHost&,AudioEngine&,FileSystem&);
}
