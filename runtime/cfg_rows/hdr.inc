// HDR output (vk_hdr.c): on at start (the tonemap shader is swapped as shaders load); the nits apply at once.
// Rows: runtime/cfg_rows/README.md.
CFG_ROW("HDR", "display", "0", "0|1", RESTART)
CFG_ROW("HDR_PEAK_NITS", "display", "1000", "400..10000", LIVE)
CFG_ROW("HDR_GAME_NITS", "display", "203", "80..500", LIVE)
CFG_ROW("HDR_UI_NITS", "display", "203", "80..500", LIVE)
CFG_ROW("HDR_HUE", "display", "50", "0..100", LIVE)
