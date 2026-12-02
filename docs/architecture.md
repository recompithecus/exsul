# Architecture

How the Switch build of *Xenoblade Chronicles X: Definitive Edition* becomes a native Windows x86-64 program. The upstream projects it builds on are listed under Credits in the [README](../README.md).

## Starting points

Two MIT projects cover different halves of the problem:

| | LAS Recomp | MacNativeGames |
|---|---|---|
| Game | *Link's Awakening* | *Xenoblade Chronicles X: Definitive Edition* 1.0.0 + 2.0.0 |
| CPU | ARM64 lifted to C, runs on x86-64 | Original ARM64 code runs directly on Apple silicon |
| OS boundary | IPC services and SVCs | ~163 `nn::*` SDK functions replaced by symbol, 38 SVCs |
| Graphics | Own NVN layer on Vulkan, own Maxwell translator | NVN front end + Metal 4 back end, Ryujinx translator |
| Useful to us | Lifter, NEON-to-C lowering, Windows memory layer, tests | Everything XCX-specific: host behaviour, NVN front end, version tables, patches, shader list |

MacNativeGames cannot run on x86-64 as is: its CPU path executes ARM64 code natively. LAS Recomp's host only covers what *Link's Awakening* calls. The port takes the CPU half from LAS Recomp and the game half from MacNativeGames, and writes the parts neither has: a lifter that scales to XCX, and a Vulkan back end for the NVN front end.

## Pipeline

### 1. Input

- Base 1.0.0 (`0100F2C0115B6000`) and one cumulative update (`0100F2C0115B6800`), NSP or XCI, plus the keys of the user's console.
- ExeFS and RomFS extraction: MacNativeGames' Python extractor (Python 3.14 for `compression.zstd`, `.venv-py314`).
- Update merging: hactool at `1d64a83` with MacNativeGames' BKTR patches, built by `tools/build_hactool.py`.
- Verification: MacNativeGames' `expected-v*.json` hashes of ExeFS, RomFS and fonts.
- Primary version: 1.4.3, the last update; performance work targets it. It replaced all three modules of the earlier updates (new SDK 20.5.22, RELR relocations, audio renderer REV15) and builds with `--version v143`, `recomp/patches-v143.txt`. 1.2.1 is a second target on the same build path; 1.0.0, 1.1.2 and 1.2.1 share `sdk`, `subsdk0` and `rtld` byte for byte, so only `main` differs among them. Saves load on either.
- Windows driver: `tools/extract.py` runs the vendored extractors (`tools/vendor/macnativegames/`) and identifies the update by the SHA-256 of its `main`. hactool has no Darwin `funopen` here, so the base Program NCA is copied out of the NSP before the BKTR merge (about 17 GB of temporary space).

### 2. CPU: lift ARM64 to C

- Modules: `main`, `sdk`, `subsdk0`. `rtld` is dropped and linking is done by the host, as MacNativeGames does.
- Base: LAS Recomp's hand-written decoder (`lifter.py`) and NEON/FP lowering (`simd_c.py`, `simd.h`), MIT. Output: one C function per guest function, direct calls for `BL`, an address-keyed table for indirect branches.
- Rewritten for XCX scale:
  - generator runs in parallel processes, with bounded memory per worker;
  - jump tables resolved by our own symbolic pass instead of Unicorn, which keeps GPL code out of the shipped generator;
  - `LDXP`/`STXP` (128-bit exclusive pairs) supported;
  - no 64 MB limit on `main`; `subsdk*` loaded;
  - NZCV and the six most used general registers of each function kept in C locals instead of the `Cpu`
    (`recomp/flags.py`, `recomp/regs.py`): registers are stored back where they changed, before calls, SVCs and
    exits, and reloaded after them. A call reloads only X0-X18 and X30, as AAPCS64 has the callee preserve X19-X29 and
    SP; `gen.py --no-callee-saved-trust` reloads those too.
- Coverage oracle: MacNativeGames' NSO rewriter lists every site where game code touches the OS (SVCs, TLS reads, counter reads, `x18`, exclusive windows, jump tables): 68,968 sites in 1.4.3 `main`. The lifter must handle every one.
- Memory: guest address equals host address, all below 2^39 (IPC encodes 39-bit addresses). The heap, stacks and the alias region are reserved with `MEM_WRITE_WATCH`, so the graphics back end can ask which pages the CPU wrote since the last upload (`runtime/memory.c`).
- Indirect branches go through `rt_dispatch` (`runtime/dispatch.c`), which looks the target up in the address table and tail-calls it.
- Testing: LAS Recomp's differential harness, every lifted instruction class checked against Unicorn (test-only, never linked into the game).

### 3. Host

- Portable C from MacNativeGames: threads and synchronisation, IPC, memory services, fs/RomFS, time, account, applet, audio renderer and effects. The Apple pieces (mach VM, CommonCrypto, AudioToolbox, GameController) are replaced with Win32 and SDL3.
- SDK boundary at the `nn::*` function level, matching MacNativeGames. Only `audren:u` and `sm:` are real IPC services.
- Window, keyboard and mouse: Win32 (`gfx_window.c`, `input_win.c`). Gamepad and audio output: SDL3. Voice: libopus (BSD). Movies: the SDK's `movie::Decoder` is replaced by a host VP9 decoder over libvpx (BSD, static; `runtime/ov_movie.c`), because FFmpeg from MSYS2 is a GPL build.
- zstd: most RomFS files of 1.4.3 are zstd frames. The patch set `zstd` sends the game's two decoder entry points to
  libzstd on the host (`ov_zstd.c`, `XCX_ZSTD_NATIVE`); the lifted decoder took almost three times as long.
- Settings and menu: every key with its default is in one table (`cfg.c`), collected from one row file per area or
  feature (`runtime/cfg_rows/`, its README; `tools/cfg_rows.py` writes the list of them the build includes), read from `xcx.ini` and `XCX_*` variables and written back when the in-game menu changes it. The menu and the performance overlay are Dear ImGui,
  drawn into the swapchain image (`runtime/ui/`); their text is in `ui_text.c` (English, Russian).
- OS calls the host makes go through `runtime/platform/` (`platform.h`, `win32.c`), so a Linux or macOS host adds one file instead of touching the rest. The split is not finished: `tools/check_platform.py` lists the Win32 uses left in the other files.

#### Threads and cores

Every guest thread is a host thread. XCX assumes Horizon's scheduler: three application cores, a thread runs only on a core in its affinity mask, and a higher-priority thread takes a core from a lower-priority one. The game keeps per-core data without locks and relies on that, so the host models it (`runtime/kernel.c`):

- Three virtual cores. A guest thread runs guest code only while it holds a core; the others wait in a priority-ordered list.
- Preemption. When a waiting thread has a better priority than a holder on a core it may use, exactly one holder is flagged. The holder checks the flag at its next SVC and at every indirect call (`rt_dispatch`: two loads when nobody waits), checks again under the kernel lock that a better thread still waits, and only then hands its core over. The indirect-call check comes from SavageWindRecomp's BotW port; checking only at SVCs left a better thread waiting up to 26 ms.
- Asynchronous preemption (from MacNativeGames 8bf0893, on unless `XCX_ASYNC_PREEMPT=0`). Game code can run for
  milliseconds with neither (`XCX_CORE_DIAG=1` measures it): a waiter that has spun 250 us suspends the holder and,
  if its host rip is in lifted code at host depth 0 (not inside a host call or SVC), moves it to `kern_ap_stub`, which
  saves the volatile registers and gives the core up there. A holder of a guest mutex counts at the priority of its
  best waiter, and one inside an SDK spin lock (TLR+0x100 `disable_count`) is not preempted: its interrupt flag is set
  and the switch happens at SVC 0x36. `XCX_ASYNC_PREEMPT=2` keeps those two without interrupting. The interruption is
  Win32 (SuspendThread, SetThreadContext); another host needs a signal handler there, as MacNativeGames has.
- Host work gives the core back. Queue submits, presents, GPU waits, shader translation, `nn::fs` calls and NVN memory pool setup run without a core (`NVN_BLOCKING`, `kern_core_away`), as the Switch blocks those threads in IPC, so a thread blocked in the driver or on a file does not hold up guest threads.
- Spin waits. Loops that only another thread can end (857 in 1.4.3, 864 in 1.2.1, found by `tools/spin_waits.py`, the
  nxnative search) send their back-edges through `rt_spin_gate`, which pauses the core once per pass and hands it to a
  waiter after 50 us of polling (`XCX_SPIN`, `XCX_SPIN_HANDOFF_US`).
- `XCX_FREE_CORES=1` turns the gate off, for experiments.

### 4. Graphics

- NVN front end from MacNativeGames (`nvn_api_*.c`, `nvn_obj.h`, texture layout and deswizzle). The game records command buffers through it; nothing reaches the GPU until the game submits.
- Vulkan 1.3 back end in place of MacNativeGames' Metal one. At `QueueSubmitCommands` the recorded NVN commands are replayed into Vulkan command buffers (`vk_exec*.c`).
- Memory pools. Apple's unified memory let MacNativeGames use the game's pools zero-copy. The back end imports the pools as host memory (`VK_EXT_external_memory_host`). On a discrete GPU, pools bound as buffers are mirrored in device-local memory and the pages the CPU wrote (write watch, above) are uploaded before a replay; idle pool regions are made read-only so the write-watch queries skip them (`vk_memory.c`). GPU-rendered textures are written back when the CPU reads them: on a pool invalidate, on a CPU copy, and for small targets once the CPU waits for a fence (`vk_texture.c`).
- Replay thread. `XCX_REPLAY_ASYNC=1` moves the replay off the submitting thread onto a queue at most one frame behind the game; reads of GPU results wait for the newest writer instead of draining the queue (`vk_backend.c`). It is off by default. On a Steam Deck, where the game thread's CPU work is the limit, it raises the frame rate by about 36 to 39% with the limit at 60 ([steam-deck.md](steam-deck.md)).
- Snapshot at submit. With the replay thread a submission's mirror sync runs up to a frame after the game submitted it, when the game may already be writing the next frame's vertex and storage data; those bytes in this frame's mirror show as vertices stretched into spikes, mostly at the start of camera pans in heavy scenes. `XCX_MIRROR_COW=1` (Advanced tab, *Snapshot GPU data at submit*, a sub-row of the replay thread's; off by default, applies after a restart) reads guest memory as it was at the submit, by copy-on-write. At each submit the 64 KiB blocks (`XCX_MIRROR_COW_BLOCK`, 4 to 2048 KiB) of the mirrored pools that the last 4 replayed submissions synced are made read-only, in 2 MiB regions written within the last 8 submissions; frozen regions and those in their thaw hold are skipped. A game write to such a block first saves it, while the replay still needs it, into an arena (`XCX_MIRROR_COW_MIB`, default 256; a block met with the arena full is read live instead, and the log warns), then makes it writable. The sync reads the saved copy, or the block itself while it is still protected (`mem_cow_read`), leaving out the ranges of GPU write-backs whose fence had not signaled. Copies are dropped once the replay has recorded the last submission each covers, and regions without a fault or a new protect for 30 submissions are released. First-use copies and flushed ranges are still read live, since some bytes arrive there without write watch seeing them. It costs about 1 ms a frame in a busy scene (`memory.c` `mem_cow_protect`, `vk_memory.c` `mirror_sync`). Without mirrored pools (`XCX_MEMORY=import`, or `auto` on an integrated GPU) there is nothing to snapshot and it does nothing.
- Recorder thread. The Vulkan calls the replay makes into its command buffer are made by a thread of their own (`vk_rec.c`, after Savage Wind Recomp and LAS Recomp): each `vkCmd*` (and `vkUpdateDescriptorSetWithTemplate` of a set it binds next) copies its arguments into a packet of a ring and the recorder makes the calls in order; calls into other command buffers are made at once; the recorder also ends the command buffer, and the submit waits until it has. In the town on an RX 9070 the replay takes 17% less time on the submitting thread. `XCX_VK_RECORDER=0` makes every call on the submitting thread.
- Uniform snapshot. The game rewrites per-object uniform blocks on other threads soon after it submits the frame
  that reads them, while the replay still records it. At the start of a submission's replay every uniform range it
  binds from CPU-written pools is copied, and the draws bind the copy (`vk_usnap.c`, after MacNativeGames'
  `XCX_UBO_SNAPSHOT`); without it, late draws read another object's matrix.
- Driver data. The NVN driver keeps a per-stage constant bank (c0) that shaders read for things like point size, dispatch size and base instance. The back end fills it the way the driver does.
- Shaders: the Ryujinx translator 1.3.2 with MacNativeGames' patches and ours (`tools/xlate/patches/`), built with .NET 10 NativeAOT as `xcx_xlate.exe` and run as a separate process. Its SPIR-V goes to Vulkan directly. `tools/prepare_shaders.py` (its census, `tools/shader_census.py`, reads the shader containers of the game's data archive) and `xcx.exe --prepare-shaders` translate and compile every game shader's default variant and the vertex shader variants play meets ahead of play (about 25,000 for 2.0.0), in the background at the game's first start ([shaders.md](shaders.md)); the rest are translated on first use and cached on disk.
- Pipelines: `VK_EXT_graphics_pipeline_library` where the driver has it. Shader stages are compiled ahead into libraries; a draw that meets a new state links them at once (fast link), and an optimised pipeline replaces the linked one when a background thread finishes it. Pipeline keys seen in play are saved and built at boot. A draw whose pipeline is not ready is skipped when one of its pass's targets was rendered in the previous frame, and waits otherwise, so one-shot passes are never lost; a full-screen draw is skipped as well rather than waiting (`XCX_PIPE_SKIP`); the stage libraries a waiting draw needs are built on idle workers in parallel (`XCX_PIPE_WAIT`). Without the extension, a missing pipeline is built on a worker and the draw waits or is skipped by the same rule.
- Resolution. Patch sets make the game read its output, swapchain and scene sizes from the patch page
  (MacNativeGames' sites); `resolution.c` sets them from `output_res` and `render_scale` and grows the texture heap
  and the application pool to match. When the window is larger than the output, `vk_fsr.c` runs AMD FSR 1 (EASU,
  RCAS) on the present.
- DLSS (`vk_dlss.c`, `upscaler = dlss`, read at start; ported from TotK Recomp's `vk_dlaa.c`). NVIDIA DLSS through the
  driver's NGX core loaded at run time (no SDK code compiled in), with `nvngx_dlss.dll` next to the exe. It replaces the
  game's FXAA draw, which is also its scaling draw: DLSS reads the post-processed light target at the scene size and
  writes the output-sized picture the interface is drawn over (DLAA at render scale 100, upscaling below). The scene's
  draws get a sub-pixel Halton viewport jitter (full-screen draws excepted); camera motion vectors are reprojected from
  the scene depth through this and last frame's view-projection of the scene camera block (vertex c3, 0x300 bytes), in
  double precision on the CPU. Objects that move on their own get their own motion (`vk_exec_draw.c`, `XCX_DLSS_OBJMV`,
  on by default): the shader translator keeps last frame's position output (patch 0010), and a second pass redraws each
  moving draw into the motion target with an equal depth test, reading last frame's place and bone palette from a GPU
  copy taken after the frame's motion pass. A menu's model view (Ground Gear, Fashion Gear) is a G-buffer of its own and
  gets a DLAA feature at its size; its scaling draw writes colour only, so `dlss_rgb.comp` puts DLSS's picture back under
  the target's own alpha.
- Depth of field (`bokeh`, `vk_bokeh.c`, live, off by default). As the game's scaling pass begins (before DLSS and
  FXAA read the light target), three compute passes blur what is far away: a half-size copy in linear light with a
  blur radius from each pixel's distance (the scene depth through the scene camera block's projection), a disc gather
  that keeps sharp near objects out of the blur and weighs bright taps more (bokeh), and a full-size blend that keeps
  the game's own pixels where the radius is under half a pixel, blitted back into the light target. Its scene
  detection follows `vk_dlss_pass`; the interface is drawn later, so it stays sharp. The sky (depth exactly 1) stays
  sharp unless `bokeh_sky = 1`. The clouds, drawn over it without depth by one program (recognised by its guest code
  hash in `vk_exec_draw.c`), get their own row (`bokeh_clouds`): at their first draw the open render pass is ended and
  the light target copied, and copied again when the next pass begins; the difference is a cloud mask.
- HDR (`hdr = 1`, `vk_hdr.c`, after TotK Recomp's). The game's tonemap pass scales its r11g11b10f scene by the
  exposure gain, clamps it to 0..1 and grades it through a 16x16x16 LUT, writing back into the same image; FXAA draws
  that into the 8-bit window texture, which clips it, and the HUD goes on top. With HDR on, the tonemap's fragment
  shader (recognised by its constant and resource names, not a hash) runs as `shaders/hdr_tonemap.frag`: within the
  SDR white it is the game's, above it the LUT grades the colour scaled into range and highlights go on up to the
  display's peak, stored in the float image. The present takes the window texture and, where it shows the scene, adds
  back what the float image holds above the SDR white (a menu or movie frame, drawn without the tonemap, stays SDR);
  a compute pass turns that into PQ code values in Rec. 2020 for an HDR10 swapchain, which FSR 1 or the blit then
  scale; the in-game menu is drawn into an RGBA8 image and blended on at the HUD's white. Without an HDR10 surface
  format (Windows with "Use HDR" off, a compositor without colour management) the swapchain and the tonemap stay SDR.
  `XCX_SHOTS` reads the window texture, so its pictures clip highlights in HDR.
- Occlusion queries never block the CPU; a result that is not ready counts as visible.
- ASTC textures are uploaded as they are where the device reports `textureCompressionASTC_LDR`, and decoded by a compute shader everywhere else (`vk_astc.c`, `XCX_ASTC`). The CPU decoder (`tex_astc*.c`) is the fallback and the test oracle.
- Draw state. A draw whose program, bound state and textures repeat reuses the previous draw's shaders and skips rebuilding its descriptor sets; descriptor sets are written through update templates (`vk_exec_draw.c`, `vk_pipeline.c`). Behind the previous draw's pipeline, a 1024-entry table of recent pipeline states (compared whole) catches draws that alternate between a few states. Every replay pipeline has the same dynamic state list, so with `XCX_DYN_DELTA` (on by default) a draw records only the dynamic state commands whose values changed since the last ones in the command buffer, across pipeline binds. Template writes to allocated sets go through the recorder thread's ring (`rec_update_tpl`, `vk_rec.c`) ahead of their bind, so the replay thread does not wait on the driver for them.
- Allocation: Vulkan Memory Allocator. Debugging: Vulkan validation layers, per-pass frame dumps (`XCX_DUMP`, `vk_dump.c`) and a flight recorder (`XCX_FLIGHT`), whose `frames.tsv` has the CPU time each frame of the thread that replays the draws (`replay_cpu_ms`: the replay thread with `replay_async = 1`, else the render thread, which then also does its own work) and of the recorder thread (`rec_cpu_ms`, 0 without it), from the threads' cycle counts on Windows and their CPU clocks on Linux. On Windows the sampling profiler (`XCX_PROFILE`) takes only those threads, with call chains, when `XCX_PROFILE_REPLAY` is set; `tools/prof_report.py` reads its output. RenderDoc cannot capture, because it hides `VK_EXT_external_memory_host` from the application.

Maxwell behaviour the back end has to match, and the XCX bugs other ports fixed: [maxwell.md](maxwell.md).

Why Vulkan rather than D3D12 or wgpu:

- The translator emits SPIR-V, which Vulkan consumes as is. D3D12 would add a SPIR-V to DXIL step; wgpu would add SPIR-V to WGSL through Naga and drop features the game uses (bindless textures, some atomics).
- LAS Recomp's Vulkan back end is a working reference on Windows.
- The same back end runs on Linux.

### 5. Toolchain

- Generated C: MSYS2 UCRT64 Clang + LLD. The generated code uses GNU extensions (`__int128`, `musttail`, vector types) that `cl.exe` cannot compile.
- Host code: the same Clang, C11.
- Builds: `tools/build_game.py` writes a Ninja file and runs MSYS2 Ninja. Every object is hashed before linking, because a faulty RAM module once flipped bits in stored objects.
- Analysis: Ghidra with the Switch loader, Capstone, `llvm-objdump`.
- Players: the installer ([installer.md](installer.md)) builds the game code on the player's machine with a bundled llvm-mingw, so no recompiled code is ever distributed.

