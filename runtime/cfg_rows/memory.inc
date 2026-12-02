// Advanced: textures and memory.
// Rows: runtime/cfg_rows/README.md.
CFG_ROW("ASTC", "performance", "auto", "auto|gpu|native|cpu", RESTART)
CFG_ROW("MEMORY", "performance", "auto", "auto|import|mirror|verify", RESTART)
CFG_ROW("TEX_ALIAS", "performance", "1", "0|1", RESTART)
CFG_ROW("ZSTD_NATIVE", "performance", "1", "0|1", RESTART)
CFG_ROW("ZSTD_CHECK", "performance", "0", "0|1", RESTART)
CFG_KEY("ASTC_TIME")
CFG_KEY("RES_BUFFER")
CFG_KEY("SHADOW")
CFG_KEY("UBO_SNAPSHOT")
CFG_KEY("VRAM_HEADROOM")
CFG_KEY("VRAM_LIMIT")
