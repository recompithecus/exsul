// Catalog of the text the host shows the player (ui_text.h). One array per catalog language, indexed by UiTextId: a new
// string gets an id in ui_text.h and an entry in every language that has one (a missing entry falls back to English).
// The software keyboard has every language; the menu has English and Russian.
#include <stdatomic.h>
#include <string.h>

#include "cfg.h"
#include "ov.h"
#include "platform/platform.h"
#include "ui_text.h"

typedef struct { const char *lang; const char *const *text; } Row;

// The language names are the same in every row.
#define LANG_NAMES \
    [UI_MENU_LANGNAME_EN] = "English", [UI_MENU_LANGNAME_JA] = "日本語", [UI_MENU_LANGNAME_FR] = "Français", \
    [UI_MENU_LANGNAME_DE] = "Deutsch", [UI_MENU_LANGNAME_IT] = "Italiano", [UI_MENU_LANGNAME_ES] = "Español", \
    [UI_MENU_LANGNAME_NL] = "Nederlands", [UI_MENU_LANGNAME_RU] = "Русский", \
    [UI_MENU_LANGNAME_ZH_HANS] = "简体中文", [UI_MENU_LANGNAME_ZH_HANT] = "繁體中文", [UI_MENU_LANGNAME_KO] = "한국어"

// SWKBD: TITLE, PROMPT, DEFAULT_NAME, OK, CANCEL, PAD_HINT. The default name is the player character's canonical one,
// in Latin letters in every language (the SDL text entry's font has none for Japanese, Chinese or Korean names).
#define SWKBD(title, prompt, name, ok, cancel, hint) \
    [UI_SWKBD_TITLE] = title, [UI_SWKBD_PROMPT] = prompt, [UI_SWKBD_DEFAULT_NAME] = name, [UI_SWKBD_OK] = ok, \
    [UI_SWKBD_CANCEL] = cancel, [UI_SWKBD_PAD_HINT] = hint, LANG_NAMES

static const char *const text_en[UI_TEXT_COUNT] = {
    [UI_MENU_TAB_MODS] = "Mods",
    [UI_MODS_LIBRARY] = "Mod library",
    [UI_MODS_LOADING] = "Reading the mod library...",
    [UI_MODS_DOWNLOADING] = "Installing %s: %.1f of %.1f MB",
    [UI_MODS_WORKING] = "Working on %s...",
    [UI_MODS_REFRESH] = "Refresh",
    [UI_MODS_INSTALL] = "Install",
    [UI_MODS_UPDATE] = "Update",
    [UI_MODS_REMOVE] = "Remove",
    [UI_MODS_REMOVE_CONFIRM] = "Press again to remove",
    [UI_MODS_ON] = "On",
    [UI_MODS_STATE_AVAILABLE] = "Not installed",
    [UI_MODS_STATE_ON] = "On",
    [UI_MODS_STATE_OFF] = "Off",
    [UI_MODS_STATE_UPDATE] = "Update available",
    [UI_MODS_STATE_PARTS] = "%d of %d parts on",
    [UI_MODS_HIDDEN] = "%d more mods are not listed here: the list holds %d. XCX Setup's Mods window lists them all.",
    [UI_MODS_BY] = "by %s",
    [UI_MODS_SOURCE] = "Install downloads %.1f MB from the author's page, %s, and checks it against the library.",
    [UI_MODS_KIND_ROMFS] = "Game files. Switching applies to what the game loads next (a new area, a menu, a model "
                           "coming into view); mods that change data tables apply after a restart. A save made with a "
                           "mod can lose missions or items it added when the mod is removed.",
    [UI_MODS_KIND_LUA] = "Lua mod. Installing and switching apply at the next start of the game.",
    [UI_MODS_EMPTY] = "No mods yet. When the library has been read, its mods are listed here to install.",
    [UI_MODS_LUA] = "Lua mod settings",
    [UI_MODS_NO_LUA] = "No Lua mods running. Lua mods turned on in the library start with the next start of the game.",
    [UI_MENU_TAB_CHEATS] = "Cheats",
    [UI_MENU_CHEATS] = "Cheats",
    [UI_MENU_CHEATS_DESC] = "Shows the Cheats tab, where cheats are switched on one by one. Off keeps every cheat off; "
                            "the ones chosen are kept for the next time.",
    [UI_CHEATS_CREDITS] = "Cheat codes by pspmaster, TomSwitch, ranma99vn, Nic87, zzpong and WiduraGoez, collected by "
                          "Muezaa. Thank you!",
    [UI_CHEATS_WARN] = "Cheats change the running game and the save it writes. Back up your saves first.",
    [UI_CHEATS_NONE] = "No cheats for this version of the game. A mod's cheats go in mods/<mod>/cheats/, in a file "
                       "named after the build below.",
    [UI_CHEATS_DESC] = "Applies at once, 12 times a second, and stays on after a restart.",
    [UI_CHEATS_BUILTIN] = "Comes with the recomp. Applies once a save is loaded, 12 times a second, and stays on after "
                          "a restart.",
    [UI_CHEATS_MASTER] = "A master code: it always runs, because other cheats of the file may depend on it.",
    [UI_CHEATS_REFUSED] = "Some of its writes went to memory that cannot be written. It was probably made for another "
                          "version of the game.",
    [UI_CHEATS_CODE] = "This cheat changes the game's code. The game here is compiled ahead of time, so it cannot be "
                       "changed that way while running.",
    [UI_CHEATS_BAD] = "This cheat is not valid: a line of it is not code the format knows.",
    [UI_CHEATS_NOTE_CODE] = "changes code, cannot run", [UI_CHEATS_NOTE_BAD] = "not valid",
    [UI_CHEATS_NOTE_MASTER] = "always on",
    [UI_CHEATS_RELOAD] = "Reload cheats",
    [UI_CHEATS_RELOAD_DESC] = "Reads the cheat files again, for adding or editing one while the game runs.",
    [UI_CHEATS_OTHER_BUILDS] = "%d mods have cheats only for other versions of the game, so they do not load.",
    [UI_CHEATS_WHERE] = "Cheat files", [UI_CHEATS_BUILD] = "Game build for cheat files: %s",
    [UI_CHEATS_PATCHED] = "Changes the game's code. The setup built it into the game, so it switches at once and stays on "
                          "after a restart.",
    [UI_CHEATS_NOT_BUILT] = "Changes the game's code, which has to be built into the game: run the setup again (Install "
                            "or Update) to add this cheat, then restart.",
    [UI_CHEATS_UNSUPPORTED] = "Changes the game's code in a way the setup cannot build into the recompiled game yet.",
    [UI_CHEATS_NOTE_SETUP] = "needs the setup again",
    [UI_CHEATS_BUTTONS] = "\n\nActs only while its buttons are held (button mask %X).",
    [UI_MODS_PRIORITY] = "Mod priority",
    [UI_MODS_PRIORITY_NOTE] = "Game-file mods that are on, highest priority first. Where two have the same file, the "
                              "higher one's copy is used. Data tables (bdat) that several of them change are merged, "
                              "and where two set the same value the higher one's is kept.",
    [UI_MODS_UP] = "Up",
    [UI_MODS_DOWN] = "Down",
    [UI_MODS_MERGES] = "Data tables as merged when the game started (every line is in the report next to the merged file, in the profile folder's bdat-merge)",
    [UI_MODS_MERGES_STALE] = "The mods above have changed since the game started. The game reads its data tables only at start-up, so the change applies after a restart.",
    [UI_MODS_TURN_OFF] = "Turn off",
    [UI_MODS_MERGE_NOW] = "Merge now",
    [UI_MODS_MERGE_NOW_DESC] = "Merges the mods as they are now in the background and shows the result here before you restart. The next start then uses it without merging again.",
    [UI_MODS_MERGING] = "Merging the mods as they are now...",
    [UI_MODS_MERGES_NEXT] = "Data tables at the next start (already merged: restart to use them)",
    [UI_MODS_MERGES_NEXT_NONE] = "No data table needs merging with the mods as they are now.",
    [UI_MODS_MERGES_START] = "As merged when the game started",
    [UI_MODS_MERGE_AUTO] = "Merge automatically when the mods change",
    [UI_MODS_MERGE_AUTO_DESC] = "Merges a changed list in the background slightly after the last change, without Merge now.",
    [UI_MODS_PRIORITY_OF] = "Priority %d of %d in the Mod priority list below.",
    [UI_MODS_DETAILS_HINT] = "Shows or hides this mod's lines from the merge reports.",
    [UI_MODS_DETAILS_NONE] = "The merge reports have nothing more about this mod.",
    [UI_MODS_UNDO] = "Revert to the start-up list",
    [UI_MODS_UNDO_DESC] = "Puts the list back as the game started with it. A mod whose files were updated since still needs a restart.",
    [UI_MODS_RESTART] = "Restart now",
    [UI_MODS_RESTART_CONFIRM] = "Restart the game now? Anything since your last save will be lost.",
    [UI_MODS_RESTART_YES] = "Restart",
    [UI_MODS_RESTART_NO] = "Cancel",
    [UI_MODS_RESTART_FAILED] = "The game could not be started again. Close it and start it yourself.",
    [UI_MODS_LIST_WRITE_FAILED] = "The list of mods could not be written; it is unchanged (the log says why).",
    [UI_MODS_CHANGED_UPDATED] = "updated after the game started",
    [UI_MODS_CHANGED_ON] = "turned on after the game started",
    [UI_CHEATS_LIST] = "Show",
    [UI_CHEATS_LIST_DESC] = "Switches between the cheats that come with the recomp and the ones from cheat files in the "
                            "mods folder. Cheats of both lists can be on at the same time.",
    [UI_CHEATS_LIST_BUILTIN] = "Built-in cheats (%d)", [UI_CHEATS_LIST_FILES] = "Cheat files (%d)",
    [UI_CHEATS_CHEST_NOTE] = "\n\nA chest that holds a key item (a door key a mission needs, say) keeps the color "
                             "the game rolled for it, so key items still drop.",
    [UI_SWKBD_GRID_HINT] = "Controller: %s selects a key, %s confirms, %s cancels. D-pad or left stick moves. %s: Backspace. %s: Delete. Hold %s: Shift. %s: Caps Lock. %s / %s: text cursor.",
    [UI_SWKBD_SHIFT] = "Caps Lock", [UI_SWKBD_MOMENTARY_SHIFT] = "Shift",
    [UI_SWKBD_PALETTE] = "Controller keyboard: Latin letters, digits and space. You can also type with your keyboard.",
    [UI_SWKBD_SPACE] = "Space", [UI_SWKBD_BACKSPACE] = "Backspace", [UI_SWKBD_UNBOUND] = "Unbound",
    SWKBD("Text entry", "Enter a name", "Cross", "OK", "Cancel", "Controller: A = OK, B = Cancel"),

    [UI_MENU_TITLE] = "Settings",
    [UI_MENU_TAB_DISPLAY] = "Display", [UI_MENU_TAB_GRAPHICS] = "Graphics", [UI_MENU_TAB_GAME] = "Game",
    [UI_MENU_TAB_SOUND] = "Sound", [UI_MENU_TAB_CONTROLS] = "Controls", [UI_MENU_TAB_ADVANCED] = "Advanced",
    [UI_MENU_CONTINUE] = "Continue", [UI_MENU_QUIT] = "Quit game",
    [UI_QUIT_CONFIRM] = "Quit the game? Progress since the last save is lost.", [UI_QUIT_YES] = "Yes", [UI_QUIT_NO] = "No",
    [UI_MENU_ON] = "On", [UI_MENU_OFF] = "Off", [UI_MENU_AUTO] = "Automatic", [UI_MENU_DEFAULT_MARK] = "default",
    [UI_MENU_AFTER_RESTART] = "after restart", [UI_MENU_SET_BY_ENV] = "set by environment variable",
    [UI_MENU_SAVE_FAILED] = "could not save settings",
    [UI_MENU_VERSION] = "XCX Recomp %s, game %s",

    [UI_MENU_FULLSCREEN] = "Display mode",
    [UI_MENU_FULLSCREEN_DESC] = "Window: a window of the size below. Borderless: a window without a frame over the "
                                "whole monitor; the taskbar and Alt+Tab work over it. Fullscreen: the game may take the "
                                "monitor for itself, at the desktop's resolution. F11 switches between the window and "
                                "the last full mode.",
    [UI_MENU_MODE_WINDOW] = "Window", [UI_MENU_MODE_BORDERLESS] = "Borderless", [UI_MENU_MODE_FULLSCREEN] = "Fullscreen",
    [UI_MENU_WINDOW_SIZE] = "Window size", [UI_MENU_WINDOW_SIZE_DESC] = "Size of the game window when not fullscreen.",
    [UI_MENU_WINDOW_SIZE_CUSTOM] = "Custom",
    [UI_MENU_PRESENT] = "Presentation", [UI_MENU_PRESENT_DESC] = "How finished frames reach the screen.",
    [UI_MENU_PRESENT_MAILBOX] = "Mailbox", [UI_MENU_PRESENT_VSYNC] = "VSync", [UI_MENU_PRESENT_IMMEDIATE] = "Immediate",
    [UI_MENU_PRESENT_IN_USE] = "in use: %s",
    [UI_MENU_GPU] = "Graphics card", [UI_MENU_GPU_DESC] = "The Vulkan device that draws the game.",
    [UI_MENU_GPU_AUTO] = "Automatic",
    [UI_MENU_PERF_OVERLAY] = "Performance overlay",
    [UI_MENU_PERF_OVERLAY_DESC] = "Frame rate in the top right corner. Full adds frame times with a graph, CPU, GPU and "
                                  "memory load, temperatures and the render thread's waits. F2 or F10 cycles the modes.",
    [UI_MENU_PERF_OFF] = "Off", [UI_MENU_PERF_FPS] = "FPS", [UI_MENU_PERF_FULL] = "Full",
    // printf format of the overlay line in FPS mode: the frame rate
    [UI_PERF_LINE_FPS] = "%.0f fps",
    [UI_MENU_PICTURE_GROUP] = "Picture", [UI_MENU_OVERLAY_GROUP] = "Overlay", [UI_MENU_QUALITY_GROUP] = "Image quality",
    [UI_MENU_OUTPUT_RES] = "Game resolution",
    [UI_MENU_OUTPUT_RES_DESC] = "The size the game draws its picture and interface in. Above 1920 x 1080 the game needs "
                                "more video memory and GPU time.",
    [UI_MENU_RENDER_SCALE] = "3D render scale",
    [UI_MENU_RENDER_SCALE_DESC] = "Size of the 3D scene relative to the game resolution; the game's FSR scales it to "
                                  "that size. Game leaves it to the game's dynamic resolution; a percentage fixes it. "
                                  "For supersampling, set the game resolution above the window's. Takes effect after "
                                  "a restart.",
    [UI_MENU_RENDER_SCALE_GAME] = "Game (dynamic)",
    [UI_MENU_ANISO] = "Anisotropic filtering",
    [UI_MENU_ANISO_DESC] = "Sharpens textures seen at a grazing angle, such as the ground ahead. Game keeps the game's "
                           "own level; 2x to 16x force it on mipmapped textures with linear minification. Comparison "
                           "and min/max reduction samplers keep the game's values. Higher is sharper and costs a little "
                           "GPU time.",
    [UI_MENU_ANISO_GAME] = "Game", [UI_MENU_ANISO_2X] = "2x", [UI_MENU_ANISO_4X] = "4x", [UI_MENU_ANISO_8X] = "8x",
    [UI_MENU_ANISO_16X] = "16x",
    [UI_MENU_UPSCALER] = "Upscaler",
    [UI_MENU_UPSCALER_DESC] = "How the picture is scaled when the window is larger than the game resolution. FSR keeps "
                              "edges and detail sharper than bilinear. NVIDIA DLSS (RTX cards) also replaces the game's "
                              "anti-aliasing: DLAA at a render scale of Game or 100, DLSS upscaling at 75, 67 or 50. "
                              "Switching to DLSS takes effect after a restart.",
    [UI_MENU_UPSCALER_FSR] = "AMD FSR 1", [UI_MENU_UPSCALER_BILINEAR] = "Bilinear",
    [UI_MENU_UPSCALER_DLSS] = "NVIDIA DLSS",
    [UI_MENU_PICTURE_FIT] = "Picture shape",
    [UI_MENU_PICTURE_FIT_DESC] = "When the window's shape differs from the game resolution's (a 16:9 game on the Steam "
                                 "Deck's 16:10 screen), keep the picture's proportions with black bars, or stretch it "
                                 "over the whole window.",
    [UI_MENU_PICTURE_FIT_KEEP] = "Keep (bars)", [UI_MENU_PICTURE_FIT_STRETCH] = "Stretch",
    [UI_MENU_WORLD_GROUP] = "World detail",
    [UI_MENU_EFFECTS_GROUP] = "Effects",
    [UI_MENU_BOKEH] = "Depth of field",
    [UI_MENU_BOKEH_DESC] = "Adds a depth of field during play: what is far away softens, like a camera focused on the "
                           "scene around you, and distant lights turn into round bokeh discs. Horizon softens only the "
                           "horizon; Vista keeps a few hundred metres sharp; Portrait starts at about a hundred "
                           "metres. Off is the game's original look. Cutscenes get it too; the HUD is never blurred.",
    [UI_MENU_BOKEH_HORIZON] = "Horizon", [UI_MENU_BOKEH_VISTA] = "Vista", [UI_MENU_BOKEH_PORTRAIT] = "Portrait",
    [UI_MENU_BOKEH_SKY] = "Sky",
    [UI_MENU_BOKEH_SKY_DESC] = "Sharp keeps space, the moons and the stars crisp while the land in the distance "
                               "softens into them. Soft blurs the sky along with everything else far away. Applies at once.",
    [UI_MENU_BOKEH_SKY_SHARP] = "Sharp", [UI_MENU_BOKEH_SKY_SOFT] = "Soft",
    [UI_MENU_BOKEH_CLOUDS] = "Clouds",
    [UI_MENU_BOKEH_CLOUDS_DESC] = "Sharp keeps the moving clouds crisp, also where they pass in front of far land. Soft "
                                  "blurs them like everything else far away, also over a sharp sky. Applies at once.",
    [UI_MENU_BOKEH_CLOUDS_SHARP] = "Sharp", [UI_MENU_BOKEH_CLOUDS_SOFT] = "Soft",
    [UI_MENU_RAIN_DROPLETS] = "Camera rain droplets",
    [UI_MENU_RAIN_DROPLETS_DESC] = "In rain the game draws round droplets just in front of the camera. They follow your "
                                   "view and land on distant ledges as big blobs. Off hides them; the falling rain and "
                                   "the splashes on the ground near you stay. Applies at once.",
    [UI_MENU_AO] = "Ambient occlusion",
    [UI_MENU_AO_DESC] = "The soft shading where surfaces meet: in corners, under ledges, in grass and leaves. Original "
                        "is the game's (soft halos). Light is sharper, in creases only; Medium adds broad shade under "
                        "bushes and foliage; Strong deepens it at full size, at some GPU cost. Applies at once.",
    [UI_MENU_AO_ORIGINAL] = "Original", [UI_MENU_AO_LIGHT] = "Light", [UI_MENU_AO_MEDIUM] = "Medium", [UI_MENU_AO_STRONG] = "Strong",
    [UI_MENU_BLOOM] = "Bloom",
    [UI_MENU_BLOOM_DESC] = "The glow around bright light: the sun, lamps, glowing parts. Original is the game's; Soft halves "
                           "the glow, for a clearer picture (above all with HDR on); Strong makes it half again as big, "
                           "Intense twice, a dreamier look; Off removes it. Applies at once.",
    [UI_MENU_BLOOM_ORIGINAL] = "Original", [UI_MENU_BLOOM_SOFT] = "Soft", [UI_MENU_BLOOM_STRONG] = "Strong", [UI_MENU_BLOOM_INTENSE] = "Intense",
    [UI_MENU_GRASS] = "Grass distance",
    [UI_MENU_GRASS_DESC] = "How far from the camera grass loads and is drawn. Original keeps the game's ranges (10 to 90 m "
                           "per grass layer); higher values multiply them, so grass appears further away and its denser "
                           "layers fill in sooner. Applies at once.",
    [UI_MENU_GRASS_ORIGINAL] = "Original", [UI_MENU_GRASS_15] = "1.5x", [UI_MENU_GRASS_2] = "2x", [UI_MENU_GRASS_3] = "3x",
    [UI_MENU_OBJECT_LOD] = "Object detail range",
    [UI_MENU_OBJECT_LOD_DESC] = "How much further from the camera trees, bushes, rocks and other map objects switch to "
                                "their detailed models. Original keeps the game's distances (under 5 to about 50 m, "
                                "depending on the object); each step adds that many metres to all of them. Higher steps "
                                "cost some CPU time per frame. Applies at once. With Adjust range to frame rate on "
                                "Auto, this is the most it will use.",
    [UI_MENU_OBJECT_LOD_ORIGINAL] = "Original", [UI_MENU_OBJECT_LOD_STEP] = "+%s m",
    [UI_MENU_OBJECT_LOD_MODE] = "Adjust range to frame rate",
    [UI_MENU_OBJECT_LOD_MODE_DESC] = "Auto lowers the object detail range above when frames take longer than the frame "
                                     "limit allows (the display's refresh rate when there is no limit), and raises it "
                                     "again, up to the range set above, when there is time to spare. Fixed always uses "
                                     "the range as set. Applies at once.",
    [UI_MENU_OBJECT_LOD_AUTO] = "Auto", [UI_MENU_OBJECT_LOD_FIXED] = "Fixed",
    [UI_MENU_OBJECT_LOD_NOW] = "now +%.0f m",
    [UI_MENU_CROWD] = "Crowd distance",
    [UI_MENU_CROWD_DESC] = "How far from you the crowd people (the walkers in NLA) appear and fade out. Original "
                           "keeps the game's distances (about 25 m); higher values multiply them. Turn on GPU "
                           "frame prep on its own thread (Advanced tab) before raising it: without it the extra "
                           "people slow busy places a lot (in the Commercial District at 4x, about 66 instead of "
                           "90 fps). Applies at once.",
    [UI_MENU_CROWD_ORIGINAL] = "Original", [UI_MENU_CROWD_STEP] = "%sx",
    [UI_MENU_SHARPNESS] = "FSR sharpness",
    [UI_MENU_SHARPNESS_DESC] = "Sharpening after FSR scaling; 0 turns it off.",
    [UI_MENU_BRIGHTNESS] = "Brightness",
    [UI_MENU_BRIGHTNESS_DESC] = "Lower it if daylight, water or white armour burn out to white. 100% is the game's own level.",
    [UI_MENU_HDR_GROUP] = "HDR",
    [UI_MENU_HDR] = "HDR output",
    [UI_MENU_HDR_DESC] = "Bright highlights on an HDR display. Needs HDR turned on in Windows (\"Use HDR\") or in a "
                         "Wayland compositor with colour management; without it the picture stays SDR. Applies after a "
                         "restart.",
    [UI_MENU_HDR_PEAK] = "Peak brightness",
    [UI_MENU_HDR_PEAK_DESC] = "Your display's peak in nits; the brightest highlights stop there.",
    [UI_MENU_HDR_GAME] = "Game brightness",
    [UI_MENU_HDR_GAME_DESC] = "Nits of the picture's white (paper white). 203 is the HDR reference; raise it in a "
                              "bright room.",
    [UI_MENU_HDR_UI] = "HUD and menu brightness",
    [UI_MENU_HDR_UI_DESC] = "Nits of the HUD's and this menu's white.",
    [UI_MENU_HDR_HUE] = "Highlight hue",
    [UI_MENU_HDR_HUE_DESC] = "How far bright colours turn towards white as they do in SDR (sun, fire, glowing armour); "
                             "0 keeps them saturated.",

    [UI_MENU_FPS_LIMIT] = "Frame rate limit",
    [UI_MENU_FPS_LIMIT_DESC] = "The most frames per second the game draws; the game's clock follows it. Above 60 is "
                               "experimental.",
    [UI_MENU_FPS_30] = "30 FPS", [UI_MENU_FPS_40] = "40 FPS", [UI_MENU_FPS_45] = "45 FPS",
    [UI_MENU_FPS_60] = "60 FPS", [UI_MENU_FPS_90] = "90 FPS", [UI_MENU_FPS_120] = "120 FPS", [UI_MENU_FPS_144] = "144 FPS",
    // the monitor's refresh rate; printf format with the rate in Hz when it is known
    [UI_MENU_FPS_DISPLAY] = "Monitor rate", [UI_MENU_FPS_DISPLAY_HZ] = "Monitor rate (%.0f Hz)",
    [UI_MENU_CUTSCENE_FPS] = "Cutscene frame rate",
    [UI_MENU_CUTSCENE_FPS_DESC] = "30 fps: every cutscene at 30, as on the console. Mixed: most in-game cutscenes at the "
                                  "frame rate limit, the rest and videos at 30. Limit: every cutscene at the limit "
                                  "(experimental). Applies after a restart.",
    [UI_MENU_CUTSCENE_30] = "30 fps", [UI_MENU_CUTSCENE_MIXED] = "Mixed", [UI_MENU_CUTSCENE_LIMIT] = "Limit",
    [UI_MENU_REALTIME] = "Game speed follows the clock",
    [UI_MENU_REALTIME_DESC] = "Steps the game by real time, so a slow frame does not slow the game down.",
    [UI_MENU_CLOTH_REALTIME] = "Cloth on the clock",
    [UI_MENU_CLOTH_REALTIME_DESC] = "Steps cloth and hair by real time as well.",
    [UI_MENU_HIGHFPS_FIX] = "High frame rate physics fix",
    [UI_MENU_HIGHFPS_FIX_DESC] = "Corrects physics that misbehave above 30 frames per second.",
    [UI_MENU_GAME_LANG] = "Game language",
    [UI_MENU_GAME_LANG_DESC] = "Language of the game's text, and of its voices unless Voice language picks them.",
    [UI_MENU_GAME_LANG_AUTO] = "Automatic",
    [UI_MENU_VOICE_LANG] = "Voice language",
    [UI_MENU_VOICE_LANG_DESC] = "Japanese or English voices with matching lip sync, whatever the text language. "
                                "Automatic leaves it to the game: Japanese voices with Japanese or Chinese text, "
                                "English otherwise. A change takes effect when the game next applies its options, "
                                "as on loading a save.",
    [UI_MENU_VOICE_JA] = "Japanese", [UI_MENU_VOICE_EN] = "English",
    [UI_MENU_OPERATION_MODE] = "Console mode",
    [UI_MENU_OPERATION_MODE_DESC] = "Whether the game thinks it runs docked or handheld.",
    [UI_MENU_MODE_DOCKED] = "Docked", [UI_MENU_MODE_HANDHELD] = "Handheld",
    [UI_MENU_DAY_NIGHT_GROUP] = "Day and night",
    [UI_MENU_DAY_LENGTH] = "Day length",
    [UI_MENU_DAY_LENGTH_DESC] = "How many real minutes a whole day takes on the in-game clock. Original is the game's own 24 "
                                "minutes, a game minute each second. Shorter days run the clock, the light and the sky "
                                "faster, longer days slower. Stopped holds the time; a time change in the game's own menu "
                                "still moves it. Takes effect at once.",
    [UI_MENU_DAY_ORIGINAL] = "Original", [UI_MENU_DAY_STOPPED] = "Stopped", [UI_MENU_DAY_STEP] = "%s min (%sx)",
    [UI_MENU_NEEDS_GAME_200] = "Needs game version 2.0.0.",
    [UI_MENU_DAY_NO_CLOCK] = "Off for this session: the game's clock was not where expected.",
    [UI_MENU_DAWN_DUSK] = "Dawn and dusk",
    [UI_MENU_DAWN_DUSK_DESC] = "How the light changes at dawn and dusk. Original is the game's own, with quick steps at "
                               "05:00 and 18:45. Smoothed keeps its times without the steps. Smoothed & Extended also "
                               "stretches them: dawn 04:00 to 08:00, dusk 17:00 to 21:00. Takes effect at once.",
    [UI_MENU_DAWN_DUSK_SMOOTHED] = "Smoothed", [UI_MENU_DAWN_DUSK_EXTENDED] = "Smoothed & Extended",
    [UI_MENU_DARK_NIGHTS] = "Night darkness",
    [UI_MENU_DARK_NIGHTS_DESC] = "How bright the night is. Darker and Darkest dim the night light on the ground, people "
                                 "and things, and keep the night sky as it is. Both fade in at dusk and out at dawn with "
                                 "the light. Takes effect at once.",
    [UI_MENU_DARK_NIGHTS_DARKER] = "Darker", [UI_MENU_DARK_NIGHTS_DARKEST] = "Darkest",

    [UI_MENU_VOLUME] = "Volume", [UI_MENU_VOLUME_DESC] = "Master volume of the game.",

    [UI_MENU_MOTION] = "Motion controls", [UI_MENU_MOTION_DESC] = "Aiming with the controller's gyroscope.",
    [UI_MENU_RUMBLE_STRENGTH] = "Vibration strength",
    [UI_MENU_RUMBLE_STRENGTH_DESC] = "How strong the controller vibrates.",
    [UI_MENU_RUMBLE_CURVE] = "Vibration curve",
    [UI_MENU_RUMBLE_CURVE_DESC] = "Lower values make weak vibration stronger.",
    [UI_MENU_RUMBLE_TRIGGERS] = "Trigger vibration (Xbox)",
    [UI_MENU_RUMBLE_TRIGGERS_DESC] = "Vibrates the triggers of an Xbox controller too.",
    [UI_MENU_GLYPH_STYLE] = "Button Icon Type",
    [UI_MENU_GLYPH_STYLE_DESC] = "Automatic: Detects input device automatically (Default)",
    [UI_MENU_GLYPH_APPEARANCE] = "Button Appearance",
    [UI_MENU_GLYPH_APPEARANCE_DESC] = "Colored - Uses colored or solid options where applicable\nStandard - Uses colorless options where applicable",
    [UI_MENU_GLYPH_UNSUPPORTED] = "Available only for the verified XCX 2.0.0 build",
    [UI_MENU_PAD_LAYOUT] = "Confirm button",
    [UI_MENU_PAD_LAYOUT_DESC] = "Which face button confirms (the game's A) and which cancels.\n"
                                "Right: by position, as on a Switch (the original). On an Xbox pad the right button "
                                "is B, so the button prompts show B for confirm, as in the XC3 recomp.\n"
                                "Bottom: by label: Xbox A, PlayStation cross. Confirm and cancel swap places.\n"
                                "Automatic: Right on Nintendo pads, Bottom on the others (default).",
    [UI_MENU_PAD_LAYOUT_AUTO] = "Automatic", [UI_MENU_PAD_LAYOUT_NINTENDO] = "Right",
    [UI_MENU_PAD_LAYOUT_XBOX] = "Bottom", [UI_MENU_PAD_LAYOUT_IN_USE] = "in use: %s",
    [UI_MENU_MOUSE_SENS] = "Mouse camera sensitivity",
    [UI_MENU_MOUSE_SENS_DESC] = "How fast the mouse turns the camera.",
    [UI_MENU_STICK_GROUP] = "Controller sticks",
    [UI_MENU_STICK_DEAD_L] = "Left stick deadzone",
    [UI_MENU_STICK_DEAD_L_DESC] = "How far the left stick has to move from its center before the game notices. Raise it if "
                                  "your character keeps walking after you let go of the stick.",
    [UI_MENU_STICK_DEAD_R] = "Right stick deadzone",
    [UI_MENU_STICK_DEAD_R_DESC] = "How far the right stick has to move from its center before the camera turns. Raise it if "
                                  "the camera keeps turning after you let go of the stick.",
    [UI_MENU_STICK_SHAPE] = "Deadzone shape",
    [UI_MENU_STICK_SHAPE_DESC] = "Per axis is the original: each direction of a stick is ignored on its own until it passes "
                                 "the deadzone, then counts in full. Round ignores the stick until its distance from the "
                                 "center passes the deadzone, in any direction, and starts from zero past it, which suits "
                                 "a drifting stick.",
    [UI_MENU_STICK_SHAPE_AXIS] = "Per axis", [UI_MENU_STICK_SHAPE_ROUND] = "Round",
    [UI_MENU_STICK_CALIBRATE] = "Calibrate stick centers",
    [UI_MENU_STICK_CALIBRATE_DESC] = "Let go of both sticks, then press: where each stick rests is measured for a second "
                                     "and becomes its center. Helps a stick that always drifts the same way; the deadzone "
                                     "covers the rest.",
    [UI_MENU_STICK_CALIBRATING] = "let go of the sticks...", [UI_MENU_STICK_CALIBRATED] = "saved",
    [UI_MENU_STICK_MOVED] = "a stick moved, try again", [UI_MENU_STICK_NO_PAD] = "no controller",
    [UI_MENU_STICK_CLEAR] = "Clear stick calibration",
    [UI_MENU_STICK_CLEAR_DESC] = "Forget the measured centers: each stick's center is where the controller reports it.",
    [UI_MENU_STICK_LEGEND] = "Grey dot: the stick. Cyan dot: what the game sees. Ring or square: the deadzone. "
                             "Cross: the calibrated center.",

    [UI_BINDS_HELP] = "Highlighted options can be cleared with the delete key.",
    [UI_BINDS_COL_KEY1] = "Key 1", [UI_BINDS_COL_KEY2] = "Key 2", [UI_BINDS_COL_PAD] = "Controller",
    [UI_BINDS_GROUP_BUTTONS] = "Keybindings", [UI_BINDS_GROUP_MOVE] = "Movement", [UI_BINDS_GROUP_CAMERA] = "Camera",
    [UI_BINDS_PRESS_KEY] = "Press a key or mouse button for %s",
    [UI_BINDS_PRESS_PAD] = "Press a controller button for %s",
    [UI_BINDS_CANCEL_HINT] = "Esc cancels, or wait %d s",
    [UI_BINDS_TAKEN] = "%s was taken from %s", [UI_BINDS_SWAPPED] = "%s swapped with %s",
    [UI_BINDS_RESET] = "Reset all buttons",
    [UI_BINDS_RESET_DESC] = "Back to the default keys and controller buttons. The button layout above applies again: remapped controller buttons stay where you put them until this reset.",
    [UI_BIND_A] = "A", [UI_BIND_B] = "B", [UI_BIND_X] = "X", [UI_BIND_Y] = "Y",
    [UI_BIND_LCLICK] = "Left stick click", [UI_BIND_RCLICK] = "Right stick click", [UI_BIND_L] = "L",
    [UI_BIND_R] = "R", [UI_BIND_ZL] = "ZL", [UI_BIND_ZR] = "ZR", [UI_BIND_PLUS] = "Plus", [UI_BIND_MINUS] = "Minus",
    [UI_BIND_LEFT] = "D-pad left", [UI_BIND_UP] = "D-pad up", [UI_BIND_RIGHT] = "D-pad right",
    [UI_BIND_DOWN] = "D-pad down",
    [UI_BIND_LSTICK_LEFT] = "Move left", [UI_BIND_LSTICK_UP] = "Move forward", [UI_BIND_LSTICK_RIGHT] = "Move right",
    [UI_BIND_LSTICK_DOWN] = "Move back",
    [UI_BIND_RSTICK_LEFT] = "Camera left", [UI_BIND_RSTICK_UP] = "Camera up", [UI_BIND_RSTICK_RIGHT] = "Camera right",
    [UI_BIND_RSTICK_DOWN] = "Camera down",
    [UI_BIND_DESC_A] = "Interact. In battle: draw weapon, use an Art.",
    [UI_BIND_DESC_B] = "Disengage target. In battle: sheathe weapon, Button Challenge.",
    [UI_BIND_DESC_X] = "Switch weapon.", [UI_BIND_DESC_Y] = "Open the map. In battle: Quick Cooldown.",
    [UI_BIND_DESC_LCLICK] = "Toggle sprint.",
    [UI_BIND_DESC_RCLICK] = "Toggle the navigation panel. In battle: toggle the target-locked camera.",
    [UI_BIND_DESC_L] = "Target enemy (cycle left).", [UI_BIND_DESC_R] = "Target enemy (cycle right).",
    [UI_BIND_DESC_ZL] = "Board Skell.", [UI_BIND_DESC_ZR] = "Jump.",
    [UI_BIND_DESC_PLUS] = "Main menu. In battle: battle commands.",
    [UI_BIND_DESC_MINUS] = "Show Overdrive guidance (during Overdrive).",
    [UI_BIND_DESC_DPAD] = "Toggle auto-camera, switch navigation tabs. In battle: toggle the target-locked camera, select an Art.",
    [UI_BIND_DESC_MOVE] = "Moves your character like the left stick. The controller's left stick always works too.",
    [UI_BIND_DESC_CAMERA] = "Turns the camera like the right stick. The mouse and the controller's right stick always "
                            "work too.",
    [UI_KEY_SPACE] = "Space", [UI_KEY_TAB] = "Tab", [UI_KEY_LSHIFT] = "Left Shift", [UI_KEY_LCTRL] = "Left Ctrl",
    [UI_KEY_UP] = "Up arrow", [UI_KEY_DOWN] = "Down arrow", [UI_KEY_LEFT] = "Left arrow",
    [UI_KEY_RIGHT] = "Right arrow",
    [UI_KEY_MOUSE_L] = "Left mouse", [UI_KEY_MOUSE_R] = "Right mouse", [UI_KEY_MOUSE_M] = "Middle mouse",
    [UI_KEY_MOUSE_X1] = "Mouse 4", [UI_KEY_MOUSE_X2] = "Mouse 5",
    [UI_KEY_ENTER] = "Enter", [UI_KEY_BACKSPACE] = "Backspace", [UI_KEY_RSHIFT] = "Right Shift",
    [UI_KEY_RCTRL] = "Right Ctrl", [UI_KEY_LALT] = "Alt", [UI_KEY_CAPSLOCK] = "Caps Lock", [UI_KEY_INSERT] = "Insert",
    [UI_KEY_DELETE] = "Delete", [UI_KEY_HOME] = "Home", [UI_KEY_END] = "End", [UI_KEY_PAGEUP] = "Page Up",
    [UI_KEY_PAGEDOWN] = "Page Down", [UI_KEY_NUM_FMT] = "Num %s",
    [UI_PAD_SOUTH] = "Bottom button", [UI_PAD_EAST] = "Right button", [UI_PAD_WEST] = "Left button",
    [UI_PAD_NORTH] = "Top button", [UI_PAD_LSTICK] = "Left stick", [UI_PAD_RSTICK] = "Right stick",
    [UI_PAD_L] = "Left bumper", [UI_PAD_R] = "Right bumper", [UI_PAD_START] = "Start", [UI_PAD_BACK] = "Back",
    [UI_PAD_DPAD_LEFT] = "D-pad left", [UI_PAD_DPAD_UP] = "D-pad up", [UI_PAD_DPAD_RIGHT] = "D-pad right",
    [UI_PAD_DPAD_DOWN] = "D-pad down", [UI_PAD_ZL] = "Left trigger", [UI_PAD_ZR] = "Right trigger",
    [UI_PAD_CROSS] = "Cross", [UI_PAD_CIRCLE] = "Circle", [UI_PAD_SQUARE] = "Square", [UI_PAD_TRIANGLE] = "Triangle",

    [UI_MENU_LANG_GROUP] = "Language",
    [UI_MENU_MENU_LANG] = "Menu language", [UI_MENU_MENU_LANG_DESC] = "Language of this menu and the overlay.",
    [UI_MENU_MENU_LANG_AUTO] = "Automatic (from Windows)",

    [UI_MENU_ADV_WARNING] = "These settings are for testing and troubleshooting. Change them only when you know why.",
    [UI_MENU_GROUP_SCHED] = "Scheduling", [UI_MENU_GROUP_SHADERS] = "Shaders and pipelines",
    [UI_MENU_GROUP_TEXMEM] = "Textures and memory", [UI_MENU_GROUP_FIXES] = "Render fixes",
    [UI_MENU_GROUP_VULKAN] = "Vulkan", [UI_MENU_GROUP_DIAG] = "Diagnostics",
    [UI_MENU_ASYNC_PREEMPT] = "Virtual core preemption",
    [UI_MENU_ASYNC_PREEMPT_DESC] = "Lets a game thread interrupt another one on the same virtual core.",
    [UI_MENU_PREEMPT_OFF] = "Off", [UI_MENU_PREEMPT_ON] = "On", [UI_MENU_PREEMPT_INHERIT] = "Inheritance only",
    [UI_MENU_REPLAY_ASYNC] = "GPU frame prep on its own thread",
    [UI_MENU_REPLAY_ASYNC_DESC] = "Prepares frames for the GPU on a separate thread instead of the game thread. Adds up to one frame of latency.",
    [UI_MENU_MIRROR_COW] = "Snapshot GPU data at submit",
    [UI_MENU_MIRROR_COW_DESC] = "With frame prep on its own thread: keeps the vertex and storage data of each frame as it was when the game submitted it, so models do not stretch into spikes at the start of camera pans with large crowds. Costs about 1 ms a frame.",
    [UI_MENU_FREE_CORES] = "Virtual core gate",
    [UI_MENU_FREE_CORES_DESC] = "Lets only one thread run per virtual core, as on the console.",
    [UI_MENU_TIMER_1MS] = "1 ms Windows timer",
    [UI_MENU_TIMER_1MS_DESC] = "Raises the system timer resolution to 1 ms for steadier frame pacing.",
    [UI_MENU_FAST_CORES] = "Prefer P-cores",
    [UI_MENU_FAST_CORES_DESC] = "On a CPU with P- and E-cores, the game's main threads prefer the fast P-cores. "
                                "No effect on other CPUs.",
    [UI_MENU_PIPE_WAIT] = "Waiting draw handling",
    [UI_MENU_PIPE_WAIT_DESC] = "Default keeps the current scheduling with a reserved worker for waiting draws; Old (draw) uses the previous scheduling.",
    [UI_MENU_PIPE_WAIT_DEFAULT] = "Default", [UI_MENU_PIPE_WAIT_DRAW] = "Old (draw)",
    [UI_MENU_PIPE_SKIP] = "Draws skipped while a pipeline builds",
    [UI_MENU_PIPE_SKIP_DESC] = "Which draws are dropped instead of waiting for their pipeline.",
    [UI_MENU_PIPE_SKIP_STRICT] = "Strict", [UI_MENU_PIPE_SKIP_ANY] = "Any",
    [UI_MENU_PIPE_SKIP_FULLSCREEN] = "Fullscreen passes",
    [UI_MENU_LIB_PREBUILD] = "Stage library prebuild",
    [UI_MENU_LIB_PREBUILD_DESC] = "At each start, builds the compute shaders this install has met or prepared, in the "
                                "background.",
    [UI_MENU_LIB_PREBUILD_THREADS] = "Stage library prebuild threads",
    [UI_MENU_LIB_PREBUILD_THREADS_DESC] = "Threads used for the prebuild; Automatic picks a number from your CPU.",
    [UI_MENU_PIPE_PREBUILD] = "Pipeline prebuild",
    [UI_MENU_PIPE_PREBUILD_DESC] = "At each start, builds again the pipelines this install has drawn before, so places you "
                                 "have been draw at once.",
    [UI_MENU_PREWARM_XLATE] = "Translator prewarm",
    [UI_MENU_PREWARM_XLATE_DESC] = "Threads that, at each start, translate again the shaders met before that are missing from "
                                 "the shader cache (after a translator update); Automatic takes half the CPU threads, at "
                                 "most 16.",
    [UI_MENU_SHADER_PREPARE] = "Prepare shaders in the background",
    [UI_MENU_SHADER_PREPARE_DESC] = "When the shaders are not prepared yet, prepares the whole game's shaders while you play, "
                                  "also those you have not met, so objects stop appearing late. Shows its progress in a corner.",
    [UI_MENU_SHADER_PREPARE_THREADS] = "Background shader threads",
    [UI_MENU_SHADER_PREPARE_THREADS_DESC] = "Threads for that; Automatic takes an eighth of the CPU threads, 1 to 4.",
    [UI_MENU_SHADER_PREPARE_NOW] = "Prepare shaders now",
    [UI_MENU_SHADER_PREPARE_NOW_DESC] = "Starts preparing the whole game's shaders now, in the background while you play, from the "
                                      "shader list. Nothing to do when they are prepared already.",
    [UI_MENU_SHADER_PREPARE_STATE_RUNNING] = "Running, %d%%",
    [UI_MENU_SHADER_PREPARE_STATE_DONE] = "Already prepared",
    [UI_MENU_SHADER_PREPARE_STATE_NO_SEED] = "No shader list",
    [UI_MENU_SHADER_PREPARE_STATE_UNAVAILABLE] = "Not available now (see xcx.log)",
    [UI_MENU_SHADER_CLEAR_FAILED] = "Could not change the mark beside xcx.exe",
    [UI_MENU_SHADER_CLEAR] = "Clear shader cache",
    [UI_MENU_SHADER_CLEAR_DESC] = "At the next start, deletes the translated shaders, the pipeline cache and the record of "
                                "what play met. For graphics that look wrong after an update. When there is a shader list and "
                                "background preparation is on, the shaders are then prepared again.",
    [UI_MENU_SHADER_CLEAR_PENDING] = "At next start (press to cancel)",
    [UI_MENU_SHADER_CLEAR_CONFIRM] = "Clear the shader cache when the game next starts?",
    [UI_MENU_SHADER_CLEAR_YES] = "Clear",
    [UI_MENU_GPL] = "Graphics pipeline library",
    [UI_MENU_GPL_DESC] = "Uses the Vulkan pipeline library extension; turn off if your driver misbehaves with it.",
    [UI_MENU_ASTC] = "ASTC texture decoding", [UI_MENU_ASTC_DESC] = "Where compressed ASTC textures are decoded.",
    [UI_MENU_ASTC_AUTO] = "Automatic", [UI_MENU_ASTC_GPU] = "GPU shader", [UI_MENU_ASTC_NATIVE] = "Native",
    [UI_MENU_ASTC_CPU] = "CPU",
    [UI_MENU_MEMORY] = "GPU memory mode", [UI_MENU_MEMORY_DESC] = "How game memory is shared with the GPU.",
    [UI_MENU_MEMORY_AUTO] = "Automatic", [UI_MENU_MEMORY_IMPORT] = "Import", [UI_MENU_MEMORY_MIRROR] = "Mirror",
    [UI_MENU_MEMORY_VERIFY] = "Verify",
    [UI_MENU_TEX_ALIAS] = "Texture aliasing", [UI_MENU_TEX_ALIAS_DESC] = "A new texture created over a live texture's memory starts with that content instead of empty.",
    [UI_MENU_LOD_GUARD] = "LOD guard", [UI_MENU_LOD_GUARD_DESC] = "Prevents objects flashing in the wrong place or a flat far field for a frame, by waiting for the game to finish rewriting level-of-detail data before the GPU reads it.",
    [UI_MENU_FIX_C0] = "Constant buffer fix",
    [UI_MENU_FIX_C0_DESC] = "Fills the driver-reserved constant bank c0 (storage sizes, dispatch size, point size, base instance) instead of reading zeros.",
    [UI_MENU_FIX_ZERO] = "Zero new GPU memory",
    [UI_MENU_FIX_ZERO_DESC] = "New GPU memory pools start zero-filled, as Switch memory does.",
    [UI_MENU_BIND_SKIP] = "Skip repeated binds",
    [UI_MENU_BIND_SKIP_DESC] = "Optimisation: skips bindings that did not change.",
    [UI_MENU_SHADER_MEMO] = "Shader memo", [UI_MENU_SHADER_MEMO_DESC] = "Optimisation: remembers shader lookups.",
    [UI_MENU_PIPE_MEMO] = "Pipeline memo", [UI_MENU_PIPE_MEMO_DESC] = "Optimisation: reuses the previous draw's pipeline, or a recent one, when its state repeats.",
    [UI_MENU_DYN_DELTA] = "Dynamic state delta", [UI_MENU_DYN_DELTA_DESC] = "Optimisation: records only the dynamic state that changed since the previous draw.",
    [UI_MENU_TEX_MEMO] = "Texture binding memo", [UI_MENU_TEX_MEMO_DESC] = "Optimisation: remembers texture descriptors between draws.",
    [UI_MENU_DESC_TEMPLATE] = "Descriptor templates",
    [UI_MENU_DESC_TEMPLATE_DESC] = "Optimisation: updates descriptors in bulk.",
    [UI_MENU_PUSH_SKIP] = "Skip repeated push constants",
    [UI_MENU_PUSH_SKIP_DESC] = "Optimisation: skips push constants that did not change.",
    [UI_MENU_SPLIT_DRAWS] = "Early GPU submission",
    [UI_MENU_SPLIT_DRAWS_DESC] = "Submits GPU work in parts every N draws between passes so the GPU starts earlier; 0 turns it off.",
    [UI_MENU_VK_VALIDATION] = "Validation layer",
    [UI_MENU_VK_VALIDATION_DESC] = "Checks every Vulkan call and slows the game down a lot.",
    [UI_MENU_VK_VALIDATION_MISSING] = "The validation layer is not installed.",
    [UI_MENU_VK_DYN_VERTEX] = "Dynamic vertex state",
    [UI_MENU_VK_DYN_VERTEX_DESC] = "Forces dynamic vertex input on or off; the default depends on the GPU.",
    [UI_MENU_VK_DYN_A2C] = "Dynamic alpha to coverage",
    [UI_MENU_VK_DYN_A2C_DESC] = "Forces dynamic alpha to coverage on or off. Default: off on AMD's driver for RDNA 2 and "
                                "older, which applies alpha to coverage while it is set off, on elsewhere.",
    [UI_MENU_VK_SUBGROUP_PIN] = "Pin subgroup size", [UI_MENU_VK_SUBGROUP_PIN_DESC] = "Fixes the shader subgroup size.",
    [UI_MENU_TRACE] = "Performance log", [UI_MENU_TRACE_DESC] = "Writes frame timings to a file.",
    [UI_MENU_FLIGHT] = "Flight recorder",
    [UI_MENU_FLIGHT_DESC] = "Keeps a short history and saves it when a frame freezes.",
    [UI_MENU_FLIGHT_SPIKE_MS] = "Freeze threshold (ms)",
    [UI_MENU_FLIGHT_SPIKE_MS_DESC] = "Frame time that counts as a freeze.",
    [UI_MENU_INPUT_RECORD] = "Input recording",
    [UI_MENU_INPUT_RECORD_DESC] = "Writes your inputs to a file for bug reports.",
    [UI_MENU_OPEN_LOG] = "Open log folder", [UI_MENU_OPEN_LOG_DESC] = "Shows the folder with the log files.",
    [UI_MENU_COPY_INFO] = "Copy system info",
    [UI_MENU_COPY_INFO_DESC] = "Copies GPU, driver, CPU, RAM and changed settings to the clipboard.",
    [UI_MENU_COPY_INFO_DONE] = "Copied", [UI_MENU_ACTION_FAILED] = "did not work",
    [UI_MENU_BUG_REPORT] = "Make a bug report",
    [UI_MENU_BUG_REPORT_DESC] = "Packs the logs, xcx.ini, the crash reports, system info and the mod lists into one "
                                "zip in the bug-reports folder and opens it. Your folders, names and network "
                                "addresses are replaced by placeholders. Attach the zip to your report.",
    [UI_MENU_BUG_REPORT_BUSY] = "writing...", [UI_MENU_BUG_REPORT_DONE] = "Saved to %s",
    [UI_MENU_BUG_REPORT_SAVE] = "Add the save to the bug report",
    [UI_MENU_BUG_REPORT_SAVE_DESC] = "Puts your save data into the zip as well, for bugs that depend on where you are "
                                     "in the game. Off each time the game starts.",
    [UI_MENU_RESET] = "Reset all settings to defaults", [UI_MENU_RESET_DESC] = "Applies to every tab.",
    [UI_MENU_RESET_CONFIRM] = "Reset every setting to its default?", [UI_MENU_RESET_YES] = "Reset",
    [UI_MENU_RESET_NO] = "Cancel",

    [UI_MENU_OV_FPS] = "%.0f FPS", [UI_MENU_OV_FRAME_MS] = "%.1f ms", [UI_MENU_OV_GAME_PCT] = "game %.0f%%",
    [UI_MENU_OV_MAX_MS] = "max %.1f ms",
    [UI_MENU_OV_GPU] = "GPU", [UI_MENU_OV_CPU] = "CPU", [UI_MENU_OV_RAM] = "RAM", [UI_MENU_OV_VRAM] = "VRAM",
    [UI_MENU_OV_TEMP] = "Temperature", [UI_MENU_OV_POWER] = "Power", [UI_MENU_OV_CLOCK] = "Clock",
    [UI_MENU_OV_NONE] = "-",
    [UI_MENU_OV_REPLAY] = "GPU frame prep", [UI_MENU_OV_GPU_TIME] = "GPU busy per frame",
    [UI_MENU_OV_PRESENT_TIME] = "GPU present per frame", [UI_MENU_OV_GPU_GAME] = "GPU use by the game",
    [UI_MENU_OV_PIPE_WAIT] = "Pipeline waits",
    [UI_MENU_OV_SHADER_WAIT] = "Shader waits", [UI_MENU_OV_TEX_UPLOADS] = "Texture uploads",
    [UI_MENU_OV_SHADER_PREPARE] = "Preparing shaders: %d%%",
    [UI_MENU_OV_FMT_PCT] = "%.0f%%", [UI_MENU_OV_FMT_TEMP] = "%.0f °C", [UI_MENU_OV_FMT_POWER] = "%.0f W",
    [UI_MENU_OV_FMT_MHZ] = "%.0f MHz", [UI_MENU_OV_FMT_GB] = "%.1f GB", [UI_MENU_OV_FMT_GB_OF] = "/ %.1f GB",
    [UI_MENU_OV_GAME_GB] = "game %.1f GB", [UI_MENU_OV_FMT_MS] = "%.2f ms", [UI_MENU_OV_PER_FRAME] = "%.1f per frame",
    [UI_MENU_OV_WINDOW] = "Window", [UI_MENU_OV_OUTPUT] = "Game image", [UI_MENU_OV_SCENE] = "3D scene",
    [UI_MENU_OV_SCALING] = "Scaling", [UI_MENU_OV_LIMIT] = "Frame limit", [UI_MENU_OV_PRESENT] = "Presentation",
    [UI_MENU_OV_FMT_SIZE] = "%ux%u", [UI_MENU_OV_FMT_SCENE] = "%ux%u, %.0f%%",
    [UI_MENU_OV_FMT_FSR] = "AMD FSR 1, sharpness %d%%", [UI_MENU_OV_SCALE_NONE] = "none (1:1)",
    [UI_MENU_OV_SCALE_BILINEAR] = "bilinear",
    [UI_MENU_OV_UPSCALER] = "Upscaler", [UI_MENU_OV_TUP_DLAA] = "NVIDIA DLAA", [UI_MENU_OV_TUP_OFF] = "off",
    [UI_MENU_OV_FMT_TUP_PENDING] = "%s (%s after restart)",
};

static const char *const text_ru[UI_TEXT_COUNT] = {
    [UI_MENU_TAB_MODS] = "Моды",
    [UI_MODS_LIBRARY] = "Библиотека модов",
    [UI_MODS_LOADING] = "Чтение библиотеки модов...",
    [UI_MODS_DOWNLOADING] = "Установка %s: %.1f из %.1f МБ",
    [UI_MODS_WORKING] = "%s: выполняется...",
    [UI_MODS_REFRESH] = "Обновить список",
    [UI_MODS_INSTALL] = "Установить",
    [UI_MODS_UPDATE] = "Обновить",
    [UI_MODS_REMOVE] = "Удалить",
    [UI_MODS_REMOVE_CONFIRM] = "Нажмите ещё раз, чтобы удалить",
    [UI_MODS_ON] = "Включён",
    [UI_MODS_STATE_AVAILABLE] = "Не установлен",
    [UI_MODS_STATE_ON] = "Включён",
    [UI_MODS_STATE_OFF] = "Выключен",
    [UI_MODS_STATE_UPDATE] = "Есть обновление",
    [UI_MODS_STATE_PARTS] = "Включено частей: %d из %d",
    [UI_MODS_HIDDEN] = "Ещё %d модов здесь не показаны: список вмещает %d. В окне «Моды» XCX Setup видны все.",
    [UI_MODS_BY] = "автор: %s",
    [UI_MODS_SOURCE] = "Установка загрузит %.1f МБ со страницы автора, %s, и сверит файл с библиотекой.",
    [UI_MODS_KIND_ROMFS] = "Файлы игры. Переключение действует на то, что игра загрузит дальше (новую область, меню, "
                           "модель в поле зрения); моды таблиц данных действуют после перезапуска. Сохранение, "
                           "сделанное с модом, может потерять добавленные им задания или предметы после его удаления.",
    [UI_MODS_KIND_LUA] = "Lua-мод. Установка и переключение действуют после следующего запуска игры.",
    [UI_MODS_EMPTY] = "Модов пока нет. Когда библиотека будет прочитана, её моды появятся здесь.",
    [UI_MODS_LUA] = "Настройки Lua-модов",
    [UI_MODS_NO_LUA] = "Lua-моды не запущены. Lua-моды, включённые в библиотеке, запустятся при следующем запуске игры.",
    [UI_MENU_TAB_CHEATS] = "Читы",
    [UI_MENU_CHEATS] = "Читы",
    [UI_MENU_CHEATS_DESC] = "Показывает вкладку «Читы», где читы включаются по одному. Выключено: все читы выключены, "
                            "выбранные сохраняются до следующего раза.",
    [UI_CHEATS_CREDITS] = "Коды читов: pspmaster, TomSwitch, ranma99vn, Nic87, zzpong и WiduraGoez, собрал Muezaa. "
                          "Спасибо!",
    [UI_CHEATS_WARN] = "Читы меняют запущенную игру и её сохранения. Сначала сделайте копию сохранений.",
    [UI_CHEATS_NONE] = "Для этой версии игры читов нет. Читы мода лежат в mods/<мод>/cheats/, в файле, названном по "
                       "сборке ниже.",
    [UI_CHEATS_DESC] = "Применяется сразу, 12 раз в секунду, и остаётся включённым после перезапуска.",
    [UI_CHEATS_BUILTIN] = "Входит в рекомпиляцию. Работает после загрузки сохранения, 12 раз в секунду, и остаётся "
                          "включённым после перезапуска.",
    [UI_CHEATS_MASTER] = "Мастер-код: работает всегда, от него могут зависеть другие читы файла.",
    [UI_CHEATS_REFUSED] = "Часть записей попала в память, недоступную для записи. Вероятно, чит сделан для другой "
                          "версии игры.",
    [UI_CHEATS_CODE] = "Этот чит меняет код игры. Игра скомпилирована заранее, поэтому так изменить её во время работы "
                       "нельзя.",
    [UI_CHEATS_BAD] = "Чит недействителен: в нём есть строка, которой нет в формате.",
    [UI_CHEATS_NOTE_CODE] = "меняет код, не запустится", [UI_CHEATS_NOTE_BAD] = "недействителен",
    [UI_CHEATS_NOTE_MASTER] = "всегда включён",
    [UI_CHEATS_RELOAD] = "Перечитать читы",
    [UI_CHEATS_RELOAD_DESC] = "Заново читает файлы читов, чтобы добавлять или править их во время игры.",
    [UI_CHEATS_OTHER_BUILDS] = "Модов с читами только для других версий игры: %d. Они не загружаются.",
    [UI_CHEATS_WHERE] = "Файлы читов", [UI_CHEATS_BUILD] = "Сборка игры для файлов читов: %s",
    [UI_CHEATS_PATCHED] = "Меняет код игры. Установщик встроил его в игру, поэтому он включается сразу и остаётся "
                          "включённым после перезапуска.",
    [UI_CHEATS_NOT_BUILT] = "Меняет код игры, поэтому его нужно встроить в игру: запустите установщик ещё раз (Install "
                            "или Update), затем перезапустите игру.",
    [UI_CHEATS_UNSUPPORTED] = "Меняет код игры так, что установщик пока не может встроить это в рекомпилированную игру.",
    [UI_CHEATS_NOTE_SETUP] = "нужен повторный запуск установщика",
    [UI_CHEATS_BUTTONS] = "\n\nДействует, только пока зажаты его кнопки (маска кнопок %X).",
    [UI_MODS_PRIORITY] = "Приоритет модов",
    [UI_MODS_PRIORITY_NOTE] = "Включённые моды файлов игры, сначала с наивысшим приоритетом. Если у двух модов есть "
                              "один и тот же файл, используется копия того, что выше. Таблицы данных (bdat), которые "
                              "меняют несколько модов, объединяются, а если два мода задают одно значение, остаётся "
                              "значение того, что выше.",
    [UI_MODS_UP] = "Выше",
    [UI_MODS_DOWN] = "Ниже",
    [UI_MODS_MERGES] = "Таблицы данных, объединённые при запуске игры (все строки есть в отчёте рядом с объединённым файлом, в папке bdat-merge профиля)",
    [UI_MODS_MERGES_STALE] = "Моды выше изменились после запуска игры. Игра читает таблицы данных только при запуске, поэтому изменение вступит в силу после перезапуска.",
    [UI_MODS_TURN_OFF] = "Выключить",
    [UI_MODS_MERGE_NOW] = "Объединить сейчас",
    [UI_MODS_MERGE_NOW_DESC] = "Объединяет моды в нынешнем виде в фоне и показывает результат здесь до перезапуска. Следующий запуск использует его, не объединяя заново.",
    [UI_MODS_MERGING] = "Объединение модов в нынешнем виде...",
    [UI_MODS_MERGES_NEXT] = "Таблицы данных при следующем запуске (уже объединены: перезапустите игру, чтобы их использовать)",
    [UI_MODS_MERGES_NEXT_NONE] = "С модами в нынешнем виде ни одну таблицу данных объединять не нужно.",
    [UI_MODS_MERGES_START] = "Как объединено при запуске игры",
    [UI_MODS_MERGE_AUTO] = "Объединять автоматически при изменении модов",
    [UI_MODS_MERGE_AUTO_DESC] = "Объединяет изменённый список в фоне вскоре после последнего изменения, без кнопки «Объединить сейчас».",
    [UI_MODS_PRIORITY_OF] = "Приоритет %d из %d в списке приоритета модов ниже.",
    [UI_MODS_DETAILS_HINT] = "Показывает или скрывает строки отчётов об объединении для этого мода.",
    [UI_MODS_DETAILS_NONE] = "В отчётах об объединении больше ничего нет об этом моде.",
    [UI_MODS_UNDO] = "Вернуть список как при запуске",
    [UI_MODS_UNDO_DESC] = "Возвращает список таким, каким он был при запуске игры. Если файлы мода с тех пор обновились, перезапуск всё равно нужен.",
    [UI_MODS_RESTART] = "Перезапустить сейчас",
    [UI_MODS_RESTART_CONFIRM] = "Перезапустить игру сейчас? Всё, что после последнего сохранения, будет потеряно.",
    [UI_MODS_RESTART_YES] = "Перезапустить",
    [UI_MODS_RESTART_NO] = "Отмена",
    [UI_MODS_RESTART_FAILED] = "Не удалось запустить игру заново. Закройте её и запустите сами.",
    [UI_MODS_LIST_WRITE_FAILED] = "Не удалось записать список модов, он остался прежним (причина в журнале).",
    [UI_MODS_CHANGED_UPDATED] = "обновлён после запуска игры",
    [UI_MODS_CHANGED_ON] = "включён после запуска игры",
    [UI_CHEATS_LIST] = "Показать",
    [UI_CHEATS_LIST_DESC] = "Переключает между читами, которые идут с рекомпом, и читами из файлов в папке модов. Читы "
                            "из обоих списков можно включать одновременно.",
    [UI_CHEATS_LIST_BUILTIN] = "Встроенные читы (%d)", [UI_CHEATS_LIST_FILES] = "Файлы читов (%d)",
    [UI_CHEATS_CHEST_NOTE] = "\n\nСундук с ключевым предметом (например, ключом от двери для миссии) сохраняет "
                             "цвет, который выпал в игре, поэтому ключевые предметы по-прежнему выпадают.",
    [UI_SWKBD_GRID_HINT] = "Контроллер: %s — выбрать клавишу, %s — подтвердить, %s — отменить. Крестовина или левый стик — перемещение. %s — назад удалить. %s — удалить вперёд. Удерживать %s — Shift. %s — Caps Lock. %s / %s — курсор.",
    [UI_SWKBD_SHIFT] = "Caps Lock", [UI_SWKBD_MOMENTARY_SHIFT] = "Shift",
    [UI_SWKBD_PALETTE] = "Клавиатура контроллера: латинские буквы, цифры и пробел. Можно вводить текст и с обычной клавиатуры.",
    [UI_SWKBD_SPACE] = "Пробел", [UI_SWKBD_BACKSPACE] = "Удалить", [UI_SWKBD_UNBOUND] = "Не назначено",
    SWKBD("Ввод текста", "Введите имя", "Cross", "ОК", "Отмена", "Контроллер: A — ОК, B — отмена"),

    [UI_MENU_TITLE] = "Настройки",
    [UI_MENU_TAB_DISPLAY] = "Экран", [UI_MENU_TAB_GRAPHICS] = "Графика", [UI_MENU_TAB_GAME] = "Игра",
    [UI_MENU_TAB_SOUND] = "Звук", [UI_MENU_TAB_CONTROLS] = "Управление", [UI_MENU_TAB_ADVANCED] = "Дополнительно",
    [UI_MENU_CONTINUE] = "Продолжить", [UI_MENU_QUIT] = "Выйти из игры",
    [UI_QUIT_CONFIRM] = "Выйти из игры? Прогресс после последнего сохранения будет потерян.", [UI_QUIT_YES] = "Да",
    [UI_QUIT_NO] = "Нет",
    [UI_MENU_ON] = "Вкл.", [UI_MENU_OFF] = "Выкл.", [UI_MENU_AUTO] = "Автоматически",
    [UI_MENU_DEFAULT_MARK] = "по умолчанию",
    [UI_MENU_AFTER_RESTART] = "после перезапуска", [UI_MENU_SET_BY_ENV] = "задано переменной окружения",
    [UI_MENU_SAVE_FAILED] = "не удалось сохранить настройки",
    [UI_MENU_VERSION] = "XCX Recomp %s, игра %s",

    [UI_MENU_FULLSCREEN] = "Режим экрана",
    [UI_MENU_FULLSCREEN_DESC] = "Окно: окно размера ниже. Без рамки: окно на весь монитор, панель задач и Alt+Tab "
                                "работают поверх. Полный экран: игра может занять монитор целиком, в разрешении "
                                "рабочего стола. F11 переключает окно и последний полноэкранный режим.",
    [UI_MENU_MODE_WINDOW] = "Окно", [UI_MENU_MODE_BORDERLESS] = "Без рамки", [UI_MENU_MODE_FULLSCREEN] = "Полный экран",
    [UI_MENU_WINDOW_SIZE] = "Размер окна", [UI_MENU_WINDOW_SIZE_DESC] = "Размер окна игры вне полноэкранного режима.",
    [UI_MENU_WINDOW_SIZE_CUSTOM] = "Другой",
    [UI_MENU_PRESENT] = "Вывод кадров", [UI_MENU_PRESENT_DESC] = "Как готовые кадры попадают на экран.",
    [UI_MENU_PRESENT_MAILBOX] = "Mailbox", [UI_MENU_PRESENT_VSYNC] = "Вертикальная синхронизация",
    [UI_MENU_PRESENT_IMMEDIATE] = "Без ожидания",
    [UI_MENU_PRESENT_IN_USE] = "сейчас: %s",
    [UI_MENU_GPU] = "Видеокарта", [UI_MENU_GPU_DESC] = "Устройство Vulkan, которое рисует игру.",
    [UI_MENU_GPU_AUTO] = "Автоматически",
    [UI_MENU_PERF_OVERLAY] = "Индикатор производительности",
    [UI_MENU_PERF_OVERLAY_DESC] = "Частота кадров в правом верхнем углу. «Полный» добавляет время кадров с графиком, "
                                  "загрузку ЦП, GPU и памяти, температуры и ожидания потока отрисовки. F2 или F10 переключают "
                                  "режимы.",
    [UI_MENU_PERF_OFF] = "Выкл.", [UI_MENU_PERF_FPS] = "FPS", [UI_MENU_PERF_FULL] = "Полный",
    [UI_PERF_LINE_FPS] = "%.0f к/с",
    [UI_MENU_PICTURE_GROUP] = "Изображение", [UI_MENU_OVERLAY_GROUP] = "Индикатор",
    [UI_MENU_QUALITY_GROUP] = "Качество изображения",
    [UI_MENU_OUTPUT_RES] = "Разрешение игры",
    [UI_MENU_OUTPUT_RES_DESC] = "Размер, в котором игра рисует картинку и интерфейс. Выше 1920 × 1080 игре нужно больше "
                                "видеопамяти и времени GPU.",
    [UI_MENU_RENDER_SCALE] = "Масштаб 3D-отрисовки",
    [UI_MENU_RENDER_SCALE_DESC] = "Размер 3D-сцены относительно разрешения игры; FSR игры доводит её до него. «Как в "
                                  "игре» — динамическое разрешение игры, процент его фиксирует. Для суперсэмплинга "
                                  "задайте разрешение игры выше окна. Применяется после перезапуска.",
    [UI_MENU_RENDER_SCALE_GAME] = "Как в игре (динамически)",
    [UI_MENU_ANISO] = "Анизотропная фильтрация",
    [UI_MENU_ANISO_DESC] = "Делает чётче текстуры под углом, например землю впереди. «Как в игре» оставляет уровень "
                           "игры; 2x–16x задают его для мипмап-текстур с линейной фильтрацией. Текстуры со "
                           "сравнением и min/max — как в игре. Выше — чётче, но больше нагрузка на GPU.",
    [UI_MENU_ANISO_GAME] = "Как в игре", [UI_MENU_ANISO_2X] = "2x", [UI_MENU_ANISO_4X] = "4x",
    [UI_MENU_ANISO_8X] = "8x", [UI_MENU_ANISO_16X] = "16x",
    [UI_MENU_UPSCALER] = "Масштабирование",
    [UI_MENU_UPSCALER_DESC] = "Как растягивается картинка, когда окно больше разрешения игры. FSR чётче билинейного. "
                              "NVIDIA DLSS (карты RTX) также заменяет сглаживание игры: DLAA при масштабе «Как в "
                              "игре» или 100, апскейл DLSS при 75, 67 или 50. Переход на DLSS — после перезапуска.",
    [UI_MENU_UPSCALER_FSR] = "AMD FSR 1", [UI_MENU_UPSCALER_BILINEAR] = "Билинейное",
    [UI_MENU_UPSCALER_DLSS] = "NVIDIA DLSS",
    [UI_MENU_PICTURE_FIT] = "Пропорции картинки",
    [UI_MENU_PICTURE_FIT_DESC] = "Когда форма окна отличается от формы разрешения игры (игра 16:9 на экране Steam Deck "
                                 "16:10), сохранять пропорции картинки с чёрными полосами или растягивать её на всё окно.",
    [UI_MENU_PICTURE_FIT_KEEP] = "Сохранять (полосы)", [UI_MENU_PICTURE_FIT_STRETCH] = "Растягивать",
    [UI_MENU_WORLD_GROUP] = "Детализация мира",
    [UI_MENU_EFFECTS_GROUP] = "Эффекты",
    [UI_MENU_BOKEH] = "Глубина резкости",
    [UI_MENU_BOKEH_DESC] = "Глубина резкости в игре: даль смягчается, огни становятся боке. «Горизонт»: "
                           "только горизонт. «Панорама»: резко на сотни метров. «Портрет»: примерно со ста метров. "
                           "«Выкл.»: как в оригинале. Действует и в роликах; интерфейс не размывается.",
    [UI_MENU_BOKEH_HORIZON] = "Горизонт", [UI_MENU_BOKEH_VISTA] = "Панорама", [UI_MENU_BOKEH_PORTRAIT] = "Портрет",
    [UI_MENU_BOKEH_SKY] = "Небо",
    [UI_MENU_BOKEH_SKY_DESC] = "«Резкое» оставляет космос, луны и звёзды чёткими, а дальняя земля мягко "
                               "переходит в них. «Мягкое» размывает небо вместе со всем далёким. Действует сразу.",
    [UI_MENU_BOKEH_SKY_SHARP] = "Резкое", [UI_MENU_BOKEH_SKY_SOFT] = "Мягкое",
    [UI_MENU_BOKEH_CLOUDS] = "Облака",
    [UI_MENU_BOKEH_CLOUDS_DESC] = "«Резкие» оставляют плывущие облака чёткими, и там, где они проходят перед "
                                  "дальней землёй. «Мягкие» размывают их, как всё далёкое. Действует сразу.",
    [UI_MENU_BOKEH_CLOUDS_SHARP] = "Резкие", [UI_MENU_BOKEH_CLOUDS_SOFT] = "Мягкие",
    [UI_MENU_RAIN_DROPLETS] = "Капли дождя у камеры",
    [UI_MENU_RAIN_DROPLETS_DESC] = "В дождь игра рисует круглые капли прямо перед камерой. Они следуют за взглядом и "
                                   "крупными пятнами ложатся на дальние уступы. «Выкл.» их скрывает; сам дождь и брызги "
                                   "рядом не меняются. Применяется сразу.",
    [UI_MENU_AO] = "Затенение (AO)",
    [UI_MENU_AO_DESC] = "Тени там, где сходятся поверхности: в углах, в траве и листве. «Как в игре» — с "
                        "ореолами. «Слабое» — чётче, только в складках; «Среднее» — ещё и тень под кустами; «Сильное» — "
                        "глубже, в полном разрешении, дороже для GPU. Применяется сразу.",
    [UI_MENU_AO_ORIGINAL] = "Как в игре", [UI_MENU_AO_LIGHT] = "Слабое", [UI_MENU_AO_MEDIUM] = "Среднее", [UI_MENU_AO_STRONG] = "Сильное",
    [UI_MENU_BLOOM] = "Свечение (bloom)",
    [UI_MENU_BLOOM_DESC] = "Ореол вокруг ярких источников: солнца, фонарей, светящихся деталей. «Как в игре» — свечение "
                           "игры; «Мягкое» вдвое слабее, чище (особенно с HDR); «Сильное» в полтора раза ярче, "
                           "«Интенсивное» вдвое; «Выкл.» убирает. Применяется сразу.",
    [UI_MENU_BLOOM_ORIGINAL] = "Как в игре", [UI_MENU_BLOOM_SOFT] = "Мягкое", [UI_MENU_BLOOM_STRONG] = "Сильное", [UI_MENU_BLOOM_INTENSE] = "Интенсивное",
    [UI_MENU_GRASS] = "Дальность травы",
    [UI_MENU_GRASS_DESC] = "Как далеко от камеры загружается и рисуется трава. «Как в игре» оставляет дальность игры "
                           "(от 10 до 90 м для каждого слоя травы); большие значения умножают её, и трава появляется "
                           "дальше, а плотные слои заполняются раньше. Применяется сразу.",
    [UI_MENU_GRASS_ORIGINAL] = "Как в игре", [UI_MENU_GRASS_15] = "1.5x", [UI_MENU_GRASS_2] = "2x",
    [UI_MENU_GRASS_3] = "3x",
    [UI_MENU_OBJECT_LOD] = "Дальность детализации объектов",
    [UI_MENU_OBJECT_LOD_DESC] = "Насколько дальше от камеры деревья, кусты и камни получают детальные модели. «Как в игре» — "
                                "расстояния игры (до 50 м); шаг добавляет метры ко всем. Чем выше, тем больше нагрузка на процессор. "
                                "При «Авто» это предел. Применяется сразу.",
    [UI_MENU_OBJECT_LOD_ORIGINAL] = "Как в игре", [UI_MENU_OBJECT_LOD_STEP] = "+%s м",
    [UI_MENU_OBJECT_LOD_MODE] = "Подстройка под частоту кадров",
    [UI_MENU_OBJECT_LOD_MODE_DESC] = "«Авто» снижает дальность, когда кадр не укладывается в ограничение частоты кадров (без него — в частоту "
                                     "экрана), и поднимает её до заданного значения, когда есть запас. «Фиксированная» — всегда заданное значение. "
                                     "Применяется сразу.",
    [UI_MENU_OBJECT_LOD_AUTO] = "Авто", [UI_MENU_OBJECT_LOD_FIXED] = "Фиксированная",
    [UI_MENU_OBJECT_LOD_NOW] = "сейчас +%.0f м",
    [UI_MENU_CROWD] = "Дальность толпы",
    [UI_MENU_CROWD_DESC] = "Как далеко появляются и исчезают прохожие в NLA. «Как в игре» — около 25 м; большие "
                           "значения умножают это. Сначала включите «Подготовка кадра для GPU в отдельном потоке» "
                           "(«Дополнительно»): без неё людные места тормозят. Действует сразу.",
    [UI_MENU_CROWD_ORIGINAL] = "Как в игре", [UI_MENU_CROWD_STEP] = "%sx",
    [UI_MENU_SHARPNESS] = "Резкость FSR",
    [UI_MENU_SHARPNESS_DESC] = "Повышение резкости после масштабирования FSR; 0 выключает его.",
    [UI_MENU_BRIGHTNESS] = "Яркость",
    [UI_MENU_BRIGHTNESS_DESC] = "Уменьшите, если дневной свет, вода или белая броня выгорают до белого. 100% — уровень самой игры.",
    [UI_MENU_HDR_GROUP] = "HDR",
    [UI_MENU_HDR] = "Вывод HDR",
    [UI_MENU_HDR_DESC] = "Яркие блики на HDR-дисплее. Нужен включённый HDR в Windows («Использовать HDR») или "
                         "Wayland-композитор с управлением цветом; без него картинка остаётся SDR. Применяется после "
                         "перезапуска.",
    [UI_MENU_HDR_PEAK] = "Пиковая яркость",
    [UI_MENU_HDR_PEAK_DESC] = "Пик вашего дисплея в нитах; самые яркие блики останавливаются на нём.",
    [UI_MENU_HDR_GAME] = "Яркость игры",
    [UI_MENU_HDR_GAME_DESC] = "Ниты белого цвета картинки (paper white). 203 — эталон HDR; в светлой комнате "
                              "поднимите.",
    [UI_MENU_HDR_UI] = "Яркость интерфейса и меню",
    [UI_MENU_HDR_UI_DESC] = "Ниты белого цвета интерфейса игры и этого меню.",
    [UI_MENU_HDR_HUE] = "Оттенок бликов",
    [UI_MENU_HDR_HUE_DESC] = "Насколько яркие цвета уходят в белый, как в SDR (солнце, огонь, светящаяся броня); "
                             "0 оставляет их насыщенными.",

    [UI_MENU_FPS_LIMIT] = "Ограничение частоты кадров",
    [UI_MENU_FPS_LIMIT_DESC] = "Наибольшее число кадров в секунду; часы игры идут по нему. Выше 60 — экспериментальный "
                               "режим.",
    [UI_MENU_FPS_30] = "30 FPS", [UI_MENU_FPS_40] = "40 FPS", [UI_MENU_FPS_45] = "45 FPS",
    [UI_MENU_FPS_60] = "60 FPS", [UI_MENU_FPS_90] = "90 FPS", [UI_MENU_FPS_120] = "120 FPS", [UI_MENU_FPS_144] = "144 FPS",
    [UI_MENU_FPS_DISPLAY] = "Как у монитора", [UI_MENU_FPS_DISPLAY_HZ] = "Как у монитора (%.0f Гц)",
    [UI_MENU_CUTSCENE_FPS] = "Частота кадров в роликах",
    [UI_MENU_CUTSCENE_FPS_DESC] = "30 кадров: все ролики в 30, как на консоли. Смешанно: большинство игровых роликов с "
                                  "ограничением частоты кадров, остальные и видео в 30. Ограничение: все ролики с "
                                  "ограничением (экспериментально). Действует после перезапуска.",
    [UI_MENU_CUTSCENE_30] = "30 кадров", [UI_MENU_CUTSCENE_MIXED] = "Смешанно", [UI_MENU_CUTSCENE_LIMIT] = "Ограничение",
    [UI_MENU_REALTIME] = "Скорость игры по часам",
    [UI_MENU_REALTIME_DESC] = "Игра идёт по реальному времени, медленный кадр её не замедляет.",
    [UI_MENU_CLOTH_REALTIME] = "Ткань по часам",
    [UI_MENU_CLOTH_REALTIME_DESC] = "Ткань и волосы тоже идут по реальному времени.",
    [UI_MENU_HIGHFPS_FIX] = "Исправление физики на высоком FPS",
    [UI_MENU_HIGHFPS_FIX_DESC] = "Исправляет физику, которая ломается при частоте выше 30 кадров в секунду.",
    [UI_MENU_GAME_LANG] = "Язык игры",
    [UI_MENU_GAME_LANG_DESC] = "Язык текста игры, а также озвучки, если её не задаёт «Язык озвучки».",
    [UI_MENU_GAME_LANG_AUTO] = "Автоматически",
    [UI_MENU_VOICE_LANG] = "Язык озвучки",
    [UI_MENU_VOICE_LANG_DESC] = "Японская или английская озвучка с синхронизацией губ при любом языке текста. "
                                "«Автоматически»: японская при японском или китайском тексте, иначе английская. "
                                "Действует, когда игра снова применит настройки (при загрузке сохранения).",
    [UI_MENU_VOICE_JA] = "Японский", [UI_MENU_VOICE_EN] = "Английский",
    [UI_MENU_OPERATION_MODE] = "Режим консоли",
    [UI_MENU_OPERATION_MODE_DESC] = "Игра считает, что консоль в док-станции или в портативном режиме.",
    [UI_MENU_MODE_DOCKED] = "В док-станции", [UI_MENU_MODE_HANDHELD] = "Портативный",
    [UI_MENU_DAY_NIGHT_GROUP] = "День и ночь",
    [UI_MENU_DAY_LENGTH] = "Длина суток",
    [UI_MENU_DAY_LENGTH_DESC] = "Сколько реальных минут длятся игровые сутки. «Как в игре» — 24 минуты. Короче — часы и "
                                "свет идут быстрее, длиннее — медленнее. «Время остановлено» держит время, но смена "
                                "времени в игре работает. Действует сразу.",
    [UI_MENU_DAY_ORIGINAL] = "Как в игре", [UI_MENU_DAY_STOPPED] = "Время остановлено",
    [UI_MENU_DAY_STEP] = "%s мин (%sx)",
    [UI_MENU_NEEDS_GAME_200] = "Нужна версия игры 2.0.0.",
    [UI_MENU_DAY_NO_CLOCK] = "Выключено до перезапуска: часы игры не найдены.",
    [UI_MENU_DAWN_DUSK] = "Рассвет и закат",
    [UI_MENU_DAWN_DUSK_DESC] = "Как меняется свет на рассвете и закате. «Как в игре» — с резкими скачками в 05:00 и "
                               "18:45. «Плавно» — те же часы без скачков. «Плавно и дольше» — ещё и дольше: рассвет "
                               "с 04:00 до 08:00, закат с 17:00 до 21:00. Действует сразу.",
    [UI_MENU_DAWN_DUSK_SMOOTHED] = "Плавно", [UI_MENU_DAWN_DUSK_EXTENDED] = "Плавно и дольше",
    [UI_MENU_DARK_NIGHTS] = "Темнота ночи",
    [UI_MENU_DARK_NIGHTS_DESC] = "Насколько светлая ночь. «Темнее» и «Темнее всего» приглушают ночной свет на земле, "
                                 "людях и предметах, а ночное небо оставляют как есть. Темнота плавно приходит на закате "
                                 "и уходит на рассвете. Действует сразу.",
    [UI_MENU_DARK_NIGHTS_DARKER] = "Темнее", [UI_MENU_DARK_NIGHTS_DARKEST] = "Темнее всего",

    [UI_MENU_VOLUME] = "Громкость", [UI_MENU_VOLUME_DESC] = "Общая громкость игры.",

    [UI_MENU_MOTION] = "Управление движением", [UI_MENU_MOTION_DESC] = "Прицеливание гироскопом контроллера.",
    [UI_MENU_RUMBLE_STRENGTH] = "Сила вибрации",
    [UI_MENU_RUMBLE_STRENGTH_DESC] = "Насколько сильно вибрирует контроллер.",
    [UI_MENU_RUMBLE_CURVE] = "Кривая вибрации",
    [UI_MENU_RUMBLE_CURVE_DESC] = "Чем ниже значение, тем сильнее слабая вибрация.",
    [UI_MENU_RUMBLE_TRIGGERS] = "Вибрация триггеров (Xbox)",
    [UI_MENU_RUMBLE_TRIGGERS_DESC] = "Вибрация и в триггерах контроллера Xbox.",
    [UI_MENU_PAD_LAYOUT] = "Кнопка подтверждения",
    // under 432 bytes of UTF-8: desc_set's 512-byte pane also holds the "set by environment variable" note
    [UI_MENU_PAD_LAYOUT_DESC] = "Какая кнопка подтверждает (A в игре).\n"
                                "Правая: по положению, как на Switch и в XC3 recomp; на Xbox это B.\n"
                                "Нижняя: по надписи: A на Xbox, крест на PlayStation.\n"
                                "Автоматически: правая для Nintendo, иначе нижняя (по умолчанию).",
    [UI_MENU_PAD_LAYOUT_AUTO] = "Автоматически", [UI_MENU_PAD_LAYOUT_NINTENDO] = "Правая",
    [UI_MENU_PAD_LAYOUT_XBOX] = "Нижняя", [UI_MENU_PAD_LAYOUT_IN_USE] = "сейчас: %s",
    [UI_MENU_MOUSE_SENS] = "Чувствительность мыши",
    [UI_MENU_MOUSE_SENS_DESC] = "Как быстро мышь поворачивает камеру.",
    [UI_MENU_STICK_GROUP] = "Стики контроллера",
    [UI_MENU_STICK_DEAD_L] = "Мёртвая зона левого стика",
    [UI_MENU_STICK_DEAD_L_DESC] = "Насколько нужно отклонить левый стик от центра, чтобы игра это заметила. Увеличьте, "
                                  "если персонаж продолжает идти, когда вы отпустили стик.",
    [UI_MENU_STICK_DEAD_R] = "Мёртвая зона правого стика",
    [UI_MENU_STICK_DEAD_R_DESC] = "Насколько нужно отклонить правый стик от центра, чтобы камера повернулась. Увеличьте, "
                                  "если камера продолжает поворачиваться, когда вы отпустили стик.",
    [UI_MENU_STICK_SHAPE] = "Форма мёртвой зоны",
    [UI_MENU_STICK_SHAPE_DESC] = "По осям — как изначально: каждое направление стика не учитывается, пока не выйдет за "
                                 "мёртвую зону, затем учитывается полностью. Круглая не учитывает стик ближе к центру, "
                                 "чем мёртвая зона, и начинает с нуля — лучше при дрейфе.",
    [UI_MENU_STICK_SHAPE_AXIS] = "По осям", [UI_MENU_STICK_SHAPE_ROUND] = "Круглая",
    [UI_MENU_STICK_CALIBRATE] = "Калибровать центр стиков",
    [UI_MENU_STICK_CALIBRATE_DESC] = "Отпустите оба стика и нажмите: в течение секунды измеряется положение покоя каждого "
                                     "стика, и оно становится его центром. Помогает, если стик всегда уводит в одну "
                                     "сторону; остальное закрывает мёртвая зона.",
    [UI_MENU_STICK_CALIBRATING] = "отпустите стики...", [UI_MENU_STICK_CALIBRATED] = "сохранено",
    [UI_MENU_STICK_MOVED] = "стик сдвинулся, ещё раз", [UI_MENU_STICK_NO_PAD] = "нет контроллера",
    [UI_MENU_STICK_CLEAR] = "Сбросить калибровку стиков",
    [UI_MENU_STICK_CLEAR_DESC] = "Забыть измеренные центры: центр каждого стика там, где его сообщает контроллер.",
    [UI_MENU_STICK_LEGEND] = "Серая точка: стик. Голубая: что видит игра. Кольцо или квадрат: мёртвая зона. "
                             "Крест: откалиброванный центр.",

    [UI_BINDS_HELP] = "Выделенные пункты можно очистить клавишей Delete.",
    [UI_BINDS_COL_KEY1] = "Клавиша 1", [UI_BINDS_COL_KEY2] = "Клавиша 2", [UI_BINDS_COL_PAD] = "Контроллер",
    [UI_BINDS_GROUP_BUTTONS] = "Привязки", [UI_BINDS_GROUP_MOVE] = "Движение", [UI_BINDS_GROUP_CAMERA] = "Камера",
    [UI_BINDS_PRESS_KEY] = "Нажмите клавишу или кнопку мыши для «%s»",
    [UI_BINDS_PRESS_PAD] = "Нажмите кнопку контроллера для «%s»",
    [UI_BINDS_CANCEL_HINT] = "Esc отменяет, или подождите %d с",
    [UI_BINDS_TAKEN] = "%s: убрано с «%s»", [UI_BINDS_SWAPPED] = "«%s» и «%s» поменялись местами",
    [UI_BINDS_RESET] = "Сбросить все кнопки",
    [UI_BINDS_RESET_DESC] = "Вернуть клавиши и кнопки контроллера по умолчанию. Снова действует раскладка кнопок выше: "
                            "переназначенные кнопки контроллера остаются на своих местах до "
                            "этого сброса.",
    [UI_BIND_A] = "A", [UI_BIND_B] = "B", [UI_BIND_X] = "X", [UI_BIND_Y] = "Y",
    [UI_BIND_LCLICK] = "Нажатие левого стика", [UI_BIND_RCLICK] = "Нажатие правого стика", [UI_BIND_L] = "L",
    [UI_BIND_R] = "R", [UI_BIND_ZL] = "ZL", [UI_BIND_ZR] = "ZR", [UI_BIND_PLUS] = "Плюс", [UI_BIND_MINUS] = "Минус",
    [UI_BIND_LEFT] = "Крестовина влево", [UI_BIND_UP] = "Крестовина вверх", [UI_BIND_RIGHT] = "Крестовина вправо",
    [UI_BIND_DOWN] = "Крестовина вниз",
    [UI_BIND_LSTICK_LEFT] = "Влево", [UI_BIND_LSTICK_UP] = "Вперёд", [UI_BIND_LSTICK_RIGHT] = "Вправо",
    [UI_BIND_LSTICK_DOWN] = "Назад",
    [UI_BIND_RSTICK_LEFT] = "Камера влево", [UI_BIND_RSTICK_UP] = "Камера вверх",
    [UI_BIND_RSTICK_RIGHT] = "Камера вправо", [UI_BIND_RSTICK_DOWN] = "Камера вниз",
    [UI_BIND_DESC_A] = "Взаимодействие. В бою: достать оружие, применить искусство.",
    [UI_BIND_DESC_B] = "Снять захват цели. В бою: убрать оружие, Button Challenge.",
    [UI_BIND_DESC_X] = "Сменить оружие.", [UI_BIND_DESC_Y] = "Открыть карту. В бою: быстрая перезарядка.",
    [UI_BIND_DESC_LCLICK] = "Включить или выключить бег.",
    [UI_BIND_DESC_RCLICK] = "Панель навигации. В бою: камера с захватом цели.",
    [UI_BIND_DESC_L] = "Выбрать врага (влево).", [UI_BIND_DESC_R] = "Выбрать врага (вправо).",
    [UI_BIND_DESC_ZL] = "Сесть в Скелл.", [UI_BIND_DESC_ZR] = "Прыжок.",
    [UI_BIND_DESC_PLUS] = "Главное меню. В бою: команды боя.",
    [UI_BIND_DESC_MINUS] = "Показать подсказки Овердрайва (во время Овердрайва).",
    [UI_BIND_DESC_DPAD] = "Автокамера, вкладки навигации. В бою: камера с захватом цели, выбор искусства.",
    [UI_BIND_DESC_MOVE] = "Двигает персонажа, как левый стик. Левый стик контроллера работает всегда.",
    [UI_BIND_DESC_CAMERA] = "Поворачивает камеру, как правый стик. Мышь и правый стик контроллера работают всегда.",
    [UI_KEY_SPACE] = "Пробел", [UI_KEY_TAB] = "Tab", [UI_KEY_LSHIFT] = "Левый Shift", [UI_KEY_LCTRL] = "Левый Ctrl",
    [UI_KEY_UP] = "Стрелка вверх", [UI_KEY_DOWN] = "Стрелка вниз", [UI_KEY_LEFT] = "Стрелка влево",
    [UI_KEY_RIGHT] = "Стрелка вправо",
    [UI_KEY_MOUSE_L] = "ЛКМ", [UI_KEY_MOUSE_R] = "ПКМ", [UI_KEY_MOUSE_M] = "СКМ", [UI_KEY_MOUSE_X1] = "Мышь 4",
    [UI_KEY_MOUSE_X2] = "Мышь 5",
    [UI_KEY_ENTER] = "Enter", [UI_KEY_BACKSPACE] = "Backspace", [UI_KEY_RSHIFT] = "Правый Shift",
    [UI_KEY_RCTRL] = "Правый Ctrl", [UI_KEY_LALT] = "Alt", [UI_KEY_CAPSLOCK] = "Caps Lock", [UI_KEY_INSERT] = "Insert",
    [UI_KEY_DELETE] = "Delete", [UI_KEY_HOME] = "Home", [UI_KEY_END] = "End", [UI_KEY_PAGEUP] = "Page Up",
    [UI_KEY_PAGEDOWN] = "Page Down", [UI_KEY_NUM_FMT] = "Num %s",
    [UI_PAD_SOUTH] = "Нижняя кнопка", [UI_PAD_EAST] = "Правая кнопка", [UI_PAD_WEST] = "Левая кнопка",
    [UI_PAD_NORTH] = "Верхняя кнопка", [UI_PAD_LSTICK] = "Левый стик", [UI_PAD_RSTICK] = "Правый стик",
    [UI_PAD_L] = "Левый бампер", [UI_PAD_R] = "Правый бампер", [UI_PAD_START] = "Start", [UI_PAD_BACK] = "Back",
    [UI_PAD_DPAD_LEFT] = "Крестовина влево", [UI_PAD_DPAD_UP] = "Крестовина вверх",
    [UI_PAD_DPAD_RIGHT] = "Крестовина вправо", [UI_PAD_DPAD_DOWN] = "Крестовина вниз", [UI_PAD_ZL] = "Левый курок",
    [UI_PAD_ZR] = "Правый курок",
    [UI_PAD_CROSS] = "Крест", [UI_PAD_CIRCLE] = "Круг", [UI_PAD_SQUARE] = "Квадрат", [UI_PAD_TRIANGLE] = "Треугольник",

    [UI_MENU_LANG_GROUP] = "Язык",
    [UI_MENU_MENU_LANG] = "Язык меню", [UI_MENU_MENU_LANG_DESC] = "Язык этого меню и индикатора.",
    [UI_MENU_MENU_LANG_AUTO] = "Автоматически (из Windows)",

    [UI_MENU_ADV_WARNING] = "Эти настройки нужны для тестов и поиска неполадок. Меняйте их, только если знаете зачем.",
    [UI_MENU_GROUP_SCHED] = "Планирование", [UI_MENU_GROUP_SHADERS] = "Шейдеры и конвейеры",
    [UI_MENU_GROUP_TEXMEM] = "Текстуры и память", [UI_MENU_GROUP_FIXES] = "Исправления графики",
    [UI_MENU_GROUP_VULKAN] = "Vulkan", [UI_MENU_GROUP_DIAG] = "Диагностика",
    [UI_MENU_ASYNC_PREEMPT] = "Вытеснение на виртуальных ядрах",
    [UI_MENU_ASYNC_PREEMPT_DESC] = "Позволяет потоку игры прервать другой поток на том же виртуальном ядре.",
    [UI_MENU_PREEMPT_OFF] = "Выкл.", [UI_MENU_PREEMPT_ON] = "Вкл.", [UI_MENU_PREEMPT_INHERIT] = "Только наследование",
    [UI_MENU_REPLAY_ASYNC] = "Подготовка кадра для GPU в отдельном потоке",
    [UI_MENU_REPLAY_ASYNC_DESC] = "Кадр для GPU готовится в отдельном потоке, а не в потоке игры. Добавляет до одного кадра задержки.",
    [UI_MENU_MIRROR_COW] = "Снимок данных GPU при отправке",
    [UI_MENU_MIRROR_COW_DESC] = "При подготовке кадра в отдельном потоке: данные вершин и буферов каждого кадра остаются такими, какими были при отправке, и модели не вытягиваются в шипы в начале поворота камеры при больших толпах. Стоит около 1 мс на кадр.",
    [UI_MENU_FREE_CORES] = "Ограничение виртуальных ядер",
    [UI_MENU_FREE_CORES_DESC] = "На каждом виртуальном ядре работает один поток, как на консоли.",
    [UI_MENU_TIMER_1MS] = "Таймер Windows 1 мс",
    [UI_MENU_TIMER_1MS_DESC] = "Повышает точность системного таймера до 1 мс для ровного темпа кадров.",
    [UI_MENU_FAST_CORES] = "Предпочитать P-ядра",
    [UI_MENU_FAST_CORES_DESC] = "На процессоре с P- и E-ядрами основные потоки игры идут на быстрые P-ядра. "
                                "На других процессорах ничего не меняет.",
    [UI_MENU_PIPE_WAIT] = "Обработка ожидающих отрисовок",
    [UI_MENU_PIPE_WAIT_DESC] = "«По умолчанию» — текущее планирование с отдельным потоком для ожидающих отрисовок; «Старый способ» — прежнее планирование.",
    [UI_MENU_PIPE_WAIT_DEFAULT] = "По умолчанию", [UI_MENU_PIPE_WAIT_DRAW] = "Старый способ",
    [UI_MENU_PIPE_SKIP] = "Пропуск отрисовок при сборке конвейера",
    [UI_MENU_PIPE_SKIP_DESC] = "Какие отрисовки отбрасываются, а не ждут свой конвейер.",
    [UI_MENU_PIPE_SKIP_STRICT] = "Строго", [UI_MENU_PIPE_SKIP_ANY] = "Любые",
    [UI_MENU_PIPE_SKIP_FULLSCREEN] = "Полноэкранные проходы",
    [UI_MENU_LIB_PREBUILD] = "Предсборка библиотек стадий",
    [UI_MENU_LIB_PREBUILD_DESC] = "При каждом запуске собирает в фоне вычислительные шейдеры, которые уже встречались или "
                                "подготовлены.",
    [UI_MENU_LIB_PREBUILD_THREADS] = "Потоки предсборки библиотек",
    [UI_MENU_LIB_PREBUILD_THREADS_DESC] = "Сколько потоков занято предсборкой; «Автоматически» — по числу ядер процессора.",
    [UI_MENU_PIPE_PREBUILD] = "Предсборка конвейеров",
    [UI_MENU_PIPE_PREBUILD_DESC] = "При каждом запуске заново собирает конвейеры, которые уже рисовались, чтобы знакомые места "
                                 "рисовались сразу.",
    [UI_MENU_PREWARM_XLATE] = "Прогрев транслятора",
    [UI_MENU_PREWARM_XLATE_DESC] = "Потоки, которые при запуске переводят заново встреченные шейдеры, которых нет в кэше "
                                 "(после обновления транслятора); «Автоматически» — половина потоков, не больше 16.",
    [UI_MENU_SHADER_PREPARE] = "Подготовка шейдеров в фоне",
    [UI_MENU_SHADER_PREPARE_DESC] = "Если шейдеры ещё не подготовлены, готовит шейдеры всей игры, в том числе ещё не "
                                  "встреченные, во время игры, чтобы объекты не появлялись с опозданием. Ход подготовки виден в углу.",
    [UI_MENU_SHADER_PREPARE_THREADS] = "Потоки фоновой подготовки",
    [UI_MENU_SHADER_PREPARE_THREADS_DESC] = "Сколько потоков на это; «Автоматически» — восьмая часть потоков процессора, от 1 до 4.",
    [UI_MENU_SHADER_PREPARE_NOW] = "Подготовить шейдеры сейчас",
    [UI_MENU_SHADER_PREPARE_NOW_DESC] = "Сразу начинает готовить шейдеры всей игры в фоне, во время игры, по списку. Если они "
                                      "уже готовы, ничего не делает.",
    [UI_MENU_SHADER_PREPARE_STATE_RUNNING] = "Идёт, %d%%",
    [UI_MENU_SHADER_PREPARE_STATE_DONE] = "Уже готовы",
    [UI_MENU_SHADER_PREPARE_STATE_NO_SEED] = "Нет списка шейдеров",
    [UI_MENU_SHADER_PREPARE_STATE_UNAVAILABLE] = "Сейчас недоступно (см. xcx.log)",
    [UI_MENU_SHADER_CLEAR_FAILED] = "Не удалось изменить отметку рядом с xcx.exe",
    [UI_MENU_SHADER_CLEAR] = "Очистить кэш шейдеров",
    [UI_MENU_SHADER_CLEAR_DESC] = "При следующем запуске удаляет готовые шейдеры, кэш конвейеров и записи о встреченном. "
                                "Помогает при ошибках графики после обновления. Если есть список шейдеров, а фоновая "
                                "подготовка включена, шейдеры затем готовятся заново.",
    [UI_MENU_SHADER_CLEAR_PENDING] = "При запуске (отменить)",
    [UI_MENU_SHADER_CLEAR_CONFIRM] = "Очистить кэш шейдеров при следующем запуске игры?",
    [UI_MENU_SHADER_CLEAR_YES] = "Очистить",
    [UI_MENU_GPL] = "Библиотека графических конвейеров",
    [UI_MENU_GPL_DESC] = "Использует расширение Vulkan для библиотек конвейеров; выключите, если драйвер с ним сбоит.",
    [UI_MENU_ASTC] = "Распаковка текстур ASTC", [UI_MENU_ASTC_DESC] = "Где распаковываются сжатые текстуры ASTC.",
    [UI_MENU_ASTC_AUTO] = "Автоматически", [UI_MENU_ASTC_GPU] = "Шейдер GPU", [UI_MENU_ASTC_NATIVE] = "Аппаратно",
    [UI_MENU_ASTC_CPU] = "Процессор",
    [UI_MENU_MEMORY] = "Режим памяти GPU", [UI_MENU_MEMORY_DESC] = "Как память игры передаётся видеокарте.",
    [UI_MENU_MEMORY_AUTO] = "Автоматически", [UI_MENU_MEMORY_IMPORT] = "Импорт", [UI_MENU_MEMORY_MIRROR] = "Зеркало",
    [UI_MENU_MEMORY_VERIFY] = "Проверка",
    [UI_MENU_TEX_ALIAS] = "Наследование содержимого текстур", [UI_MENU_TEX_ALIAS_DESC] = "Новая текстура поверх памяти живой текстуры получает её содержимое, а не пустую.",
    [UI_MENU_LOD_GUARD] = "Защита LOD", [UI_MENU_LOD_GUARD_DESC] = "Не даёт объектам мелькать не на своём месте, а дальнему плану — на кадр становиться плоским: ждёт, пока игра допишет данные уровней детализации, и только потом их читает GPU.",
    [UI_MENU_FIX_C0] = "Исправление константного буфера",
    [UI_MENU_FIX_C0_DESC] = "Заполняет зарезервированный драйвером банк констант c0 (размеры хранилищ, размер запуска, размер точки, базовый экземпляр) вместо чтения нулей.",
    [UI_MENU_FIX_ZERO] = "Обнулять новую память GPU",
    [UI_MENU_FIX_ZERO_DESC] = "Новые пулы памяти GPU заполняются нулями, как память Switch.",
    [UI_MENU_BIND_SKIP] = "Пропуск повторных привязок",
    [UI_MENU_BIND_SKIP_DESC] = "Оптимизация: пропускает неизменившиеся привязки.",
    [UI_MENU_SHADER_MEMO] = "Память шейдеров", [UI_MENU_SHADER_MEMO_DESC] = "Оптимизация: запоминает поиск шейдеров.",
    [UI_MENU_PIPE_MEMO] = "Память конвейера", [UI_MENU_PIPE_MEMO_DESC] = "Оптимизация: повторяет конвейер прошлой или недавней отрисовки, если её состояние не изменилось.",
    [UI_MENU_DYN_DELTA] = "Разница динамического состояния", [UI_MENU_DYN_DELTA_DESC] = "Оптимизация: записывает только то динамическое состояние, что изменилось с прошлой отрисовки.",
    [UI_MENU_TEX_MEMO] = "Память привязок текстур", [UI_MENU_TEX_MEMO_DESC] = "Оптимизация: запоминает дескрипторы текстур между отрисовками.",
    [UI_MENU_DESC_TEMPLATE] = "Шаблоны дескрипторов",
    [UI_MENU_DESC_TEMPLATE_DESC] = "Оптимизация: обновляет дескрипторы пачками.",
    [UI_MENU_PUSH_SKIP] = "Пропуск повторных push-констант",
    [UI_MENU_PUSH_SKIP_DESC] = "Оптимизация: пропускает неизменившиеся push-константы.",
    [UI_MENU_SPLIT_DRAWS] = "Ранняя отправка работы GPU",
    [UI_MENU_SPLIT_DRAWS_DESC] = "Отправляет работу GPU частями через каждые N отрисовок между проходами, чтобы GPU начинал раньше; 0 — выключено.",
    [UI_MENU_VK_VALIDATION] = "Слой проверки",
    [UI_MENU_VK_VALIDATION_DESC] = "Проверяет каждый вызов Vulkan и сильно замедляет игру.",
    [UI_MENU_VK_VALIDATION_MISSING] = "Слой проверки не установлен.",
    [UI_MENU_VK_DYN_VERTEX] = "Динамическое состояние вершин",
    [UI_MENU_VK_DYN_VERTEX_DESC] = "Принудительно включает или выключает динамический ввод вершин; по умолчанию зависит от GPU.",
    [UI_MENU_VK_DYN_A2C] = "Динамический alpha to coverage",
    [UI_MENU_VK_DYN_A2C_DESC] = "Принудительно включает или выключает динамический alpha to coverage. По умолчанию "
                                "выключен на драйвере AMD для RDNA 2 и более старых GPU, который применяет alpha to "
                                "coverage, даже когда он выключен, и включён на остальных.",
    [UI_MENU_VK_SUBGROUP_PIN] = "Фиксировать размер подгруппы",
    [UI_MENU_VK_SUBGROUP_PIN_DESC] = "Фиксирует размер подгруппы шейдера.",
    [UI_MENU_TRACE] = "Журнал производительности", [UI_MENU_TRACE_DESC] = "Пишет время кадров в файл.",
    [UI_MENU_FLIGHT] = "Запись последних кадров (для отчёта о фризе)",
    [UI_MENU_FLIGHT_DESC] = "Хранит короткую историю и сохраняет её, когда кадр подвисает.",
    [UI_MENU_FLIGHT_SPIKE_MS] = "Порог подвисания (мс)",
    [UI_MENU_FLIGHT_SPIKE_MS_DESC] = "Время кадра, которое считается подвисанием.",
    [UI_MENU_INPUT_RECORD] = "Запись ввода",
    [UI_MENU_INPUT_RECORD_DESC] = "Пишет ваш ввод в файл для отчёта об ошибке.",
    [UI_MENU_OPEN_LOG] = "Открыть папку журналов", [UI_MENU_OPEN_LOG_DESC] = "Показывает папку с файлами журнала.",
    [UI_MENU_COPY_INFO] = "Копировать сведения о системе",
    [UI_MENU_COPY_INFO_DESC] = "Копирует в буфер обмена видеокарту, драйвер, процессор, память и изменённые настройки.",
    [UI_MENU_COPY_INFO_DONE] = "Скопировано", [UI_MENU_ACTION_FAILED] = "не получилось",
    [UI_MENU_BUG_REPORT] = "Создать отчёт об ошибке",
    [UI_MENU_BUG_REPORT_DESC] = "Собирает журналы, xcx.ini, отчёты о сбоях, сведения о системе и списки модов в один "
                                "zip в папке bug-reports и открывает её. Ваши папки, имена и сетевые адреса заменяются "
                                "заглушками. Приложите этот zip к сообщению об ошибке.",
    [UI_MENU_BUG_REPORT_BUSY] = "запись...", [UI_MENU_BUG_REPORT_DONE] = "Сохранено в %s",
    [UI_MENU_BUG_REPORT_SAVE] = "Добавить сохранение в отчёт",
    [UI_MENU_BUG_REPORT_SAVE_DESC] = "Кладёт в zip и ваши сохранения: для ошибок, которые зависят от места в игре. "
                                     "Выключается при каждом запуске игры.",
    [UI_MENU_RESET] = "Сбросить все настройки", [UI_MENU_RESET_DESC] = "Действует на все вкладки.",
    [UI_MENU_RESET_CONFIRM] = "Сбросить все настройки к значениям по умолчанию?", [UI_MENU_RESET_YES] = "Сбросить",
    [UI_MENU_RESET_NO] = "Отмена",

    [UI_MENU_OV_FPS] = "%.0f FPS", [UI_MENU_OV_FRAME_MS] = "%.1f мс", [UI_MENU_OV_GAME_PCT] = "игра %.0f%%",
    [UI_MENU_OV_MAX_MS] = "макс. %.1f мс",
    [UI_MENU_OV_GPU] = "GPU", [UI_MENU_OV_CPU] = "ЦП", [UI_MENU_OV_RAM] = "ОЗУ", [UI_MENU_OV_VRAM] = "Видеопамять",
    [UI_MENU_OV_TEMP] = "Температура", [UI_MENU_OV_POWER] = "Мощность", [UI_MENU_OV_CLOCK] = "Частота",
    [UI_MENU_OV_NONE] = "-",
    [UI_MENU_OV_REPLAY] = "Подготовка кадра для GPU", [UI_MENU_OV_GPU_TIME] = "Занятость GPU за кадр",
    [UI_MENU_OV_PRESENT_TIME] = "Вывод на GPU за кадр",
    [UI_MENU_OV_GPU_GAME] = "Загрузка GPU игрой",
    [UI_MENU_OV_PIPE_WAIT] = "Ожидания конвейеров",
    [UI_MENU_OV_SHADER_WAIT] = "Ожидания шейдеров", [UI_MENU_OV_TEX_UPLOADS] = "Загрузки текстур",
    [UI_MENU_OV_SHADER_PREPARE] = "Подготовка шейдеров: %d%%",
    [UI_MENU_OV_FMT_PCT] = "%.0f%%", [UI_MENU_OV_FMT_TEMP] = "%.0f °C", [UI_MENU_OV_FMT_POWER] = "%.0f Вт",
    [UI_MENU_OV_FMT_MHZ] = "%.0f МГц", [UI_MENU_OV_FMT_GB] = "%.1f ГБ", [UI_MENU_OV_FMT_GB_OF] = "/ %.1f ГБ",
    [UI_MENU_OV_GAME_GB] = "игра %.1f ГБ", [UI_MENU_OV_FMT_MS] = "%.2f мс", [UI_MENU_OV_PER_FRAME] = "%.1f за кадр",
    [UI_MENU_OV_WINDOW] = "Окно", [UI_MENU_OV_OUTPUT] = "Изображение игры", [UI_MENU_OV_SCENE] = "3D-сцена",
    [UI_MENU_OV_SCALING] = "Масштабирование", [UI_MENU_OV_LIMIT] = "Лимит кадров", [UI_MENU_OV_PRESENT] = "Вывод кадров",
    [UI_MENU_OV_FMT_SIZE] = "%ux%u", [UI_MENU_OV_FMT_SCENE] = "%ux%u, %.0f%%",
    [UI_MENU_OV_FMT_FSR] = "AMD FSR 1, резкость %d%%", [UI_MENU_OV_SCALE_NONE] = "нет (1:1)",
    [UI_MENU_OV_SCALE_BILINEAR] = "билинейное",
    [UI_MENU_OV_UPSCALER] = "Апскейлер", [UI_MENU_OV_TUP_DLAA] = "NVIDIA DLAA", [UI_MENU_OV_TUP_OFF] = "выкл.",
    [UI_MENU_OV_FMT_TUP_PENDING] = "%s (%s после перезапуска)",
};

#define SWKBD_ONLY(name, ...) static const char *const name[UI_TEXT_COUNT] = {SWKBD(__VA_ARGS__)}
SWKBD_ONLY(text_ja, "文字入力", "名前を入力してください", "Cross", "OK", "キャンセル", "コントローラー: A = OK、B = キャンセル");
SWKBD_ONLY(text_fr, "Saisie de texte", "Entrez un nom", "Cross", "OK", "Annuler", "Manette : A = OK, B = Annuler");
SWKBD_ONLY(text_de, "Texteingabe", "Gib einen Namen ein", "Cross", "OK", "Abbrechen", "Controller: A = OK, B = Abbrechen");
SWKBD_ONLY(text_it, "Inserimento testo", "Inserisci un nome", "Cross", "OK", "Annulla", "Controller: A = OK, B = Annulla");
SWKBD_ONLY(text_es, "Introducir texto", "Introduce un nombre", "Cross", "Aceptar", "Cancelar",
           "Mando: A = Aceptar, B = Cancelar");
SWKBD_ONLY(text_nl, "Tekstinvoer", "Voer een naam in", "Cross", "OK", "Annuleren", "Controller: A = OK, B = Annuleren");
SWKBD_ONLY(text_pt, "Inserir texto", "Introduz um nome", "Cross", "OK", "Cancelar", "Comando: A = OK, B = Cancelar");
SWKBD_ONLY(text_zh_hans, "文字输入", "请输入名字", "Cross", "确定", "取消", "手柄：A 确定，B 取消");
SWKBD_ONLY(text_zh_hant, "文字輸入", "請輸入名字", "Cross", "確定", "取消", "手把：A 確定，B 取消");
SWKBD_ONLY(text_ko, "문자 입력", "이름을 입력하세요", "Cross", "확인", "취소", "컨트롤러: A 확인, B 취소");

static const Row rows[] = {
    {"en", text_en}, {"ja", text_ja}, {"fr", text_fr}, {"de", text_de}, {"it", text_it}, {"es", text_es},
    {"nl", text_nl}, {"pt", text_pt}, {"ru", text_ru}, {"zh-Hans", text_zh_hans}, {"zh-Hant", text_zh_hant},
    {"ko", text_ko},
};

const char *ui_text_lang(const char *code) {
    static const struct { const char *code, *lang; } map[] = {
        {"en-US", "en"}, {"en-GB", "en"}, {"fr-CA", "fr"}, {"es-419", "es"}, {"pt-BR", "pt"},
        {"zh-CN", "zh-Hans"}, {"zh-TW", "zh-Hant"},
    };
    for (size_t i = 0; i < sizeof map / sizeof *map; i++)
        if (!strcmp(code, map[i].code)) return map[i].lang;
    return code;
}

static const Row *find_row(const char *lang) {
    for (size_t i = 0; i < sizeof rows / sizeof *rows; i++)
        if (!strcmp(rows[i].lang, lang)) return &rows[i];
    return NULL;
}

int ui_text_defined(const char *lang, UiTextId id) {
    const Row *r = find_row(lang);
    return (unsigned)id < UI_TEXT_COUNT && r && r->text[id] && *r->text[id];
}

const char *ui_text_in(const char *lang, UiTextId id) {
    if ((unsigned)id >= UI_TEXT_COUNT) return "";
    return ui_text_defined(lang, id) ? find_row(lang)->text[id] : rows[0].text[id];
}

const char *ui_text(UiTextId id) { return ui_text_in(ui_text_lang(ov_language()), id); }

// The menu language, re-read when cfg_version changes. XCX_MENU_LANG "ru" or "en"; anything else (unset included)
// follows the system UI language: Russian for "ru", "ru-RU", ..., else English.
static const char *resolve_menu_lang(void) {
    const char *v = cfg_value("XCX_MENU_LANG");
    if (v && !strcmp(v, "ru")) return "ru";
    if (v && !strcmp(v, "en")) return "en";
    const char *sys = plat_ui_language();
    return sys && (!strcmp(sys, "ru") || !strncmp(sys, "ru-", 3)) ? "ru" : "en";
}

const char *menu_text(UiTextId id) {
    static _Atomic(const char *) lang = "en";
    static _Atomic unsigned seen = ~0u;
    unsigned v = cfg_version();
    if (v != atomic_load_explicit(&seen, memory_order_relaxed)) {
        atomic_store_explicit(&lang, resolve_menu_lang(), memory_order_relaxed);
        atomic_store_explicit(&seen, v, memory_order_relaxed);
    }
    return ui_text_in(atomic_load_explicit(&lang, memory_order_relaxed), id);
}
