/**
 * @file module_minit.c
 * @brief Transient KINIT probe/install logic for built-in DAIMOS modules.
 *
 * MINIT functions run in module_table.s order. Each probes its PDP-6 device or
 * prerequisite service, installs the associated MRES package when usable,
 * patches resident call/jump sites, registers PI handlers, and publishes boot
 * services for later MINIT consumers. This file is reclaimed with KINIT; only
 * the installed MRES images and patched KCORE words remain resident.
 *
 * Hardware probes deliberately avoid resident-driver dependencies because they
 * execute before those drivers exist. Fatal installation/ABI failures halt the
 * boot; absent optional hardware is normally omitted from the boot log.
 */
#include "kinit.h"
#include "module.h"
#include "mres.h"
#include "kcore_pi.h"
#include "cty.h"
#include "clk.h"
#include "pclk.h"
#include "pt.h"
#include "lpt.h"
#include "card.h"
#include "dcs.h"
#include "ge.h"
#include "dpy.h"
#include "dsk270.h"
#include "drm236.h"
#include "tty.h"
#include "wcnsls.h"
#include "ocnsls.h"
#include "storage.h"
#include "slv.h"
#include "fs_mres.h"
#include "d6fs.h"
#include "dtfs.h"
#include "blockset_mres.h"
#include "blockset_boot.h"
#include "auxstore.h"
#include "logstore.h"
#include "root_select.h"
#if DAIMOS_SWAPLESS_ONLY && \
    (!DAIMOS_PURE_MRES_ENABLED || !KINIT_TAPE_BOOT || D6FS_FS_ENABLED)
#error v1668_requires_pure_tsfs_only_kinit
#endif
#include "badmap.h"
#include "mm.h"
#include "monitorfs.h"

/* Device presence is separate from MINIT service-address publication.
 * /DEV consumes this transient bitmap; service slots exist only where a
 * later MINIT genuinely needs an entry-point address. */
static kword_t mfsdev_present;

/** @brief Mark a valid MonitorFS device ID in the transient presence bitmap. */
static void
mfsdev_present_mark(unsigned int id)
{
        if (id < MONITORFS_DEV_COUNT)
                mfsdev_present |= (kword_t)MONITORFS_PRESENT(id);
}

#define CTY_X_HANDLER           0U
#define CTY_X_PUTCHAR           1U
#define CTY_X_GETCHAR           2U
#define CTY_X_PI_TAIL           3U

#define CLK_X_HANDLER           0U
#define CLK_X_PI_SERVICE        1U
#define CLK_X_POST_HANDLER      2U
#define CLK_X_PI_TAIL           3U
#define PTR_X_READ_WORDS         0U
#define PTP_X_WRITE_WORDS        0U
#define LPT_X_PUTCHAR            0U
#define LPT_X_WRITE_S6REC        1U
#define CR_X_READ_WORDS          0U
#define CP_X_WRITE_WORDS         0U
#define DCS_X_HANDLER           0U
#define DCS_X_GETCHAR           1U
#define DCS_X_PUTCHAR           2U
#define DCS_X_PI_TAIL           3U
#define GE_X_HANDLER            0U
#define GE_X_GETCHAR            1U
#define GE_X_PUTCHAR            2U
#define GE_X_PI_TAIL            3U
#define DPY_X_HANDLER           0U
#define DPY_X_CLOCK_HANDLER     1U
#define DPY_X_CLK_TICK_LOAD     2U
#define DPY_X_PUTCHAR           3U
#define DPY_X_BANNER_INIT       4U
#define DPY_X_WRITE_WORDS       5U
#define DPY_X_REFRESH_IOWD       6U
#define TTY_X_PUTCHAR           0U
#define TTY_X_GETCHAR           1U
#define TTY_X_CTY_PUTCHAR_ADDR  2U
#define TTY_X_DCS_PUTCHAR_ADDR  3U
#define TTY_X_GE_PUTCHAR_ADDR   4U
#define TTY_X_CTY_GETCHAR_ADDR  5U
#define TTY_X_DCS_GETCHAR_ADDR  6U
#define TTY_X_GE_GETCHAR_ADDR   7U
#define TTY_X_WRITE_S6REC       8U
#define TTY_X_READ_S6REC        9U
#define TTY_X_DPY_PUTCHAR_ADDR 10U
#define TTY_X_TTYDPY_PUTCHAR   11U
#define TTY_X_TTYDPY_GETCHAR   12U
#define TTY_X_SYS_GETCHAR 13U
#define TTY_X_SYS_PUTCHAR     14U
extern kword_t native_sys_getchar_policy;
extern kword_t native_sys_putchar;
#define WCNSLS_X_READ_WORDS     0U
#define WCNSLS_X_WRITE_WORDS    1U
#define OCNSLS_X_READ           0U
#define TAPE_X_HANDLER           0U
#define TAPE_X_DTC_READ_BLOCK    1U
#define TAPE_X_MTC_SERVICE       2U
#define TAPE_X_DTC_WRITE_BLOCK   3U
#define TAPE_X_DCT_HANDLER       4U
#define TAPE_X_WATCHDOG          5U
#define TAPE_X_SYS_READ 6U
#define TAPE_X_SYS_WRITE 7U
#define TAPE_X_SYS_MTC 8U
#define DSK_X_HANDLER            0U
#define DSK_X_READ_SECTOR        1U
#define DSK_X_WRITE_SECTOR       2U
#define DSK_X_DCT_HANDLER        3U
#define DSK_X_WATCHDOG           4U
#define DRM_X_HANDLER             0U
#define DRM_X_READ_BLOCK          1U
#define DRM_X_WRITE_BLOCK         2U
#define DRM_X_WATCHDOG            3U

#define LOGSTORE_X_DISPATCH       0U
#define LOGSTORE_X_STATE          1U
#define LOGSTORE_X_READ_CALL      2U
#define LOGSTORE_X_WRITE_JUMP     3U
#define LOGSTORE_X_DIRECT_READ    4U
#define LOGSTORE_X_SYS_OPS 5U


#define DRM_PROBE_PI              7U
#define DRM_PI_MASK               0000007UL
#ifdef DAIMOS_KA10
#define DRM_NATIVE_PI_LEVEL       2U
#else
/* DMA completion must not delay the Type-136 PI3 word transfer. */
#define DRM_NATIVE_PI_LEVEL       4U
#endif
#define SLV_DPY_ALT_PI_LEVEL       6U

static unsigned int diag_putchar_addr;
static unsigned int clk_pi_handler_addr;
static unsigned int clk_pi_service_addr;
static unsigned int clk_pi_post_handler_addr;
static unsigned int clk_tick_count_addr;
extern volatile kword_t wall_clock_ticks;
static unsigned int tape_mres_base;
static unsigned int dsk_mres_base;
static unsigned int storage_router_registered;
static unsigned int dpy_pi7_reserved;
static kword_t *dtfs_runtime_dir_ptr;
unsigned int blockset_read_addr;
unsigned int blockset_write_addr;
unsigned int blockset_state_addr;
unsigned int d6fs_backing_read_addr;
unsigned int d6fs_backing_write_addr;
#if KINIT_BADMAP
static kword_t *badmap_runtime_state;
#endif

extern kword_t storage_pi_handler;
extern kword_t storage_dct_handler;
extern kword_t storage_pi_dsk_jump;
extern kword_t storage_pi_tape_jump;
extern kword_t storage_dct_dsk_jump;
extern kword_t storage_dct_tape_jump;
extern kword_t storage_clock_tape_jump;
extern kword_t storage_clock_dsk_jump;
extern kword_t storage_clock_drm_jump;
extern kword_t minit_dpy_blko_template;

extern kword_t dsk270_read_call;
extern kword_t dsk270_write_jump;
extern kword_t drm236_read_call;
extern kword_t drm236_write_jump;
extern kword_t native_sys_getchar_call;
extern kword_t sys_dtc_read_block_jump;
extern kword_t sys_dtc_write_block_jump;
/* Each direct PUSHJ is patched while KINIT is resident.  No runtime table. */
extern kword_t sys_logstore_call_0, sys_logstore_call_1;
extern kword_t sys_mtc_call_1;
extern kword_t sys_logstore_ops;
extern kword_t sys_mtc_ops;
extern kword_t native_sys_putchar_call;
extern kword_t tty_write_s6rec_call;
extern kword_t tty_read_s6rec_call;
extern kword_t ptr_read_words_call;
extern kword_t ptp_write_words_call;
extern kword_t cr_read_words_call;
extern kword_t cp_write_words_call;
extern kword_t lpt_putchar_jump;
extern kword_t lpt_write_s6rec_call;
extern kword_t dpy_close_words_call;
extern kword_t dpy_write_words_call;
extern kword_t wcnsls_read_words_call;
extern kword_t wcnsls_write_words_call;
extern kword_t ttydpy_putchar_call;
extern kword_t ttydpy_getchar_call;
extern int d6fs_reader_bootstrap_call(kword_t backing_ops);


static unsigned int pi_level_registered[PDP10_PI_LEVELS + 1U];
static unsigned int pi_level_tail[PDP10_PI_LEVELS + 1U];

static void storage_patch_jump(kword_t *word, unsigned int address);
extern kword_t native_sys_clock_table_word;
extern kword_t native_sys_settime_call;
/* Transient provider selections; missing calendar reads return zero and
 * missing SETTIME returns -1 through the fixed fallback entry points. */
static unsigned int minit_calendar_provider;
/** @brief Return the selected calendar provider or the fixed wall_time36 fallback entry. */
static unsigned int
minit_clock_target(void)
{
        return minit_calendar_provider != 0U ? minit_calendar_provider :
            (unsigned int)(unsigned long)&wall_time36;
}
static int clock_pclk_selected;
static int clock_apr_installed;

/* PCLK is a calendar source; invalid or absent hardware selects the
 * software APR calendar. Keep this probe transient in KINIT. */
static int
minit_pclk_valid(kword_t value)
{
        static const unsigned char mdays[12] = {
                31, 28, 31, 30, 31, 30, 31, 31, 30, 31, 30, 31
        };
        unsigned int year, m, d, h, n, s, bcd, limit;

        if (value == 0UL || (value & 0400000000000UL) != 0UL)
                return 0;
        bcd = (unsigned int)((value >> 26U) & 0377UL);
        if ((bcd & 017U) > 9U || (bcd >> 4U) > 9U)
                return 0;
        year = (bcd >> 4U) * 10U + (bcd & 017U);
        year += (value & 0200000000000UL) != 0UL ? 2100U : 2000U;
        if (year < 2026U || year > 2125U)
                return 0;
        m = (unsigned int)((value >> 22U) & 017UL);
        d = (unsigned int)((value >> 17U) & 037UL);
        h = (unsigned int)((value >> 12U) & 037UL);
        n = (unsigned int)((value >> 6U) & 077UL);
        s = (unsigned int)(value & 077UL);
        if (m < 1U || m > 12U || h >= 24U || n >= 60U || s >= 60U)
                return 0;
        limit = (unsigned int)mdays[m - 1U];
        if (m == 2U && year % 4U == 0U &&
            (year % 100U != 0U || year % 400U == 0U))
                ++limit;
        return d >= 1U && d <= limit;
}
static void storage_patch_module_jump(unsigned int base, kword_t *word,
    unsigned int address);
static unsigned int pi_enabled_mask;

/** @brief Return the resident dispatch-patch word for a validated PI level. */
static kword_t *
minit_pi_dispatch_slot(unsigned int level)
{
        if (level == 1U)
                return &pdp10_pi_level1_dispatch_jump;
        if (level == 2U)
                return &pdp10_pi_level2_dispatch_jump;
        if (level == 3U)
                return &pdp10_pi_level3_dispatch_jump;
        if (level == 4U)
                return &pdp10_pi_level4_dispatch_jump;
        if (level == 5U)
                return &pdp10_pi_level5_dispatch_jump;
        if (level == 6U)
                return &pdp10_pi_level6_dispatch_jump;
        return &pdp10_pi_level7_dispatch_jump;
}

/** Initialize PDP-6 low-core PI vectors and empty transient chain state. */
void
module_pi_init(void)
{
        unsigned int i;

        minit_pi_low_init();
        minit_pi_hw_clear();
        pi_enabled_mask = 0U;
        for (i = 0U; i <= PDP10_PI_LEVELS; ++i) {
                pi_level_registered[i] = 0U;
                pi_level_tail[i] = 0U;
        }
}

/**
 * Link one handler onto a PI level.
 *
 * TAIL is zero for a terminal handler.  A handler which may later gain a
 * same-level successor exports one patchable JRST tail.  Registration order
 * is the runtime poll order, so appending only requires patching the prior
 * tail and never leaves a resident handler table behind after KINIT.
 */
int
module_pi_register(unsigned int level, unsigned int handler,
    unsigned int tail)
{
        if (level < PDP10_PI_LEVEL_MIN || level > PDP10_PI_LEVEL_MAX ||
            handler == 0U)
                return -1;
        if (pi_level_registered[level] == 0U) {
                storage_patch_jump(minit_pi_dispatch_slot(level), handler);
        } else {
                if (pi_level_tail[level] == 0U)
                        return -1;
                storage_patch_jump(
                    (kword_t *)(unsigned long)pi_level_tail[level], handler);
        }
        if (tail != 0U)
                storage_patch_jump((kword_t *)(unsigned long)tail,
                    (unsigned int)(unsigned long)&pdp10_pi_dispatch_done);
        pi_level_tail[level] = tail;
        pi_level_registered[level] = 1U;
        return 0;
}

/** @brief Accumulate a PI level in the boot enable mask and publish that mask to hardware. */
static void
minit_pi_enable(unsigned int level)
{
        pi_enabled_mask |= PDP10_PI_MASK(level);
        minit_pi_hw_set((kword_t)pi_enabled_mask);
}

/** @brief Emit one SIXBIT word through the selected diagnostic output or the early console; return status. */
static int
minit_put6(kword_t word)
{
        unsigned int i;
        unsigned int ch;

        if (diag_putchar_addr == 0U) {
                kinit_put6(word);
                return 0;
        }
        for (i = 0U; i < 6U; ++i) {
                ch = (unsigned int)((word >> 30) & 077UL) + 040U;
                if (kinit_call18_1(diag_putchar_addr, (kword_t)ch) != 0)
                        return -1;
                word <<= 6;
        }
        return 0;
}

/** @brief Emit the requested number of six-character diagnostic space groups. */
static int
minit_spaces(unsigned int words)
{
        if (diag_putchar_addr == 0U) {
                kinit_put6_spaces(words);
                return 0;
        }
        while (words != 0U) {
                if (minit_put6(0) != 0)
                        return -1;
                --words;
        }
        return 0;
}

/** @brief Emit CR/LF via the selected diagnostic output or early console; propagate output failure. */
static int
minit_newline(void)
{
        if (diag_putchar_addr == 0U) {
                kinit_newline();
                return 0;
        }
        if (kinit_call18_1(diag_putchar_addr, 015) != 0)
                return -1;
        return (int)kinit_call18_1(diag_putchar_addr, 012);
}

/** @brief Halt KINIT when diagnostic output fails. */
static void
minit_output_failure(void)
{
        kinit_halt();
}

/** @brief Emit the named device's OK status line; halt on diagnostic failure. */
static void
minit_diag_ok(kword_t name)
{
        if (minit_put6(name) != 0 || minit_spaces(5U) != 0 ||
            minit_put6((kword_t)SIXBIT("  OK  ")) != 0 ||
            minit_newline() != 0)
                minit_output_failure();
}

/** @brief Emit a device name and two SIXBIT status words on one diagnostic line. */
static void
minit_diag_status6(kword_t name, kword_t first, kword_t second)
{
        if (minit_put6(name) != 0 || minit_spaces(4U) != 0 ||
            minit_put6(first) != 0 || minit_put6(second) != 0 ||
            minit_newline() != 0)
                minit_output_failure();
}

/** @brief Suppress boot diagnostics for non-detectable hardware. */
static void
minit_diag_nodev(kword_t name)
{
        /* Non-detectable hardware is omitted from the boot log. */
        (void)name;
}

/** @brief Emit the named device's NOT OK status. */
static void
minit_diag_notok(kword_t name)
{
        minit_diag_status6(name, (kword_t)SIXBIT("    NO"),
            (kword_t)SIXBIT("T OK  "));
}

/** @brief Emit the named device's NO DRV status. */
static void
minit_diag_nodrv(kword_t name)
{
        minit_diag_status6(name, (kword_t)SIXBIT("    NO"),
            (kword_t)SIXBIT(" DRV  "));
}

/** @brief Emit the named module's LOADED status. */
static void
minit_diag_loaded(kword_t name)
{
        minit_diag_status6(name, (kword_t)SIXBIT("    LO"),
            (kword_t)SIXBIT("ADED  "));
}

/** @brief Emit the 60 Hz line-clock diagnostic; halt on failure. */
static void
minit_diag_hz(void)
{
        if (minit_put6((kword_t)SIXBIT("HZ    ")) != 0 ||
            minit_spaces(4U) != 0 ||
            minit_put6((kword_t)SIXBIT("   60 ")) != 0 ||
            minit_put6((kword_t)SIXBIT("LINE  ")) != 0 ||
            minit_newline() != 0)
                minit_output_failure();
}

/** @brief Emit the named module's FAIL status and halt KINIT. */
static void
minit_fatal(kword_t name)
{
        minit_diag_status6(name, (kword_t)SIXBIT("    FA"),
            (kword_t)SIXBIT("IL    "));
        kinit_halt();
}

/** Install the current MINIT's MRES package or halt with its device name. */
static unsigned int
minit_install(kword_t name)
{
        const kword_t *package;
        unsigned int base;

        package = module_current_mres();
        if (package == 0 || mres_install(package, &base) != 0)
                minit_fatal(name);
        return base;
}

/** Resolve one export from the current relocated MRES package or halt. */
static unsigned int
minit_export(kword_t name, unsigned int base, unsigned int index)
{
        unsigned int address;

        address = mres_export(module_current_mres(), base, index);
        if (address == 0U)
                minit_fatal(name);
        return address;
}

/* Common binding leaf: validate the package export before patching. */
static void
minit_bind(kword_t name, unsigned int base,
    unsigned int index, kword_t *slot)
{
        storage_patch_jump(slot, minit_export(name, base, index));
}

extern kword_t proc_swap_reclaim;
extern kword_t proc_swap_service_one;
extern kword_t proc_swap_term;
extern kword_t backstore_bitmap_words;
extern kword_t backstore_init;
extern kword_t backstore_alloc;
extern kword_t backstore_free;
extern kword_t backstore_verify_allocated;
extern kword_t backstore_read_jump;
extern kword_t backstore_write_jump;
#if DAIMOS_PURE_MRES_ENABLED && KINIT_TAPE_BOOT
/* ROOT=auto may select TSFS at runtime despite D6FS being compiled.
 * Only a validated DTC root without BACKSTORE may select PURE.
 * The two packages are transient KINIT input; only one is installed.
 */
extern const kword_t proc_pure_mres_package[];
#endif

/** @brief Select and bind the memory backend after root discovery; install PURE only where configured and eligible. */
void
proc_swap_minit(void)
{
        kword_t name = (kword_t)SIXBIT("SWAP  ");
        unsigned int base;
        unsigned int root = root_select_class();

#if DAIMOS_SWAPLESS_ONLY
        /* This image physically has NO disk-swap candidate. Reject
         * unexpected root selection rather than relying on an
         * uninstalled module or continuing with an invalid policy.
         */
        if (root != KINIT_ROOT_DTC) {
                minit_fatal(name);
                return;
        }
#endif
        /* Root discovery precedes this MINIT. An unresolved selector
         * cannot authorize installation of either memory backend.
         * kinit_boot will diagnose an absent/unresolved root later.
         */
        if (root == KINIT_ROOT_AUTO)
                return;
#if KINIT_TAPE_BOOT
        if (root == KINIT_ROOT_DTC) {
        /* Only TSFS needs to inspect AUXST1 to decide which memory
         * backend to install. DSK/DRM roots retain the original
         * disk-swap MINIT and never try to install PURE.
         */
        /*
         * Absence/invalid AUXST1 and a validated zero-size BACKSTORE
         * both mean no swap. Neither a DSK/DRM controller nor a
         * LOGSTORE-only AUXST1 implies usable disk swap storage.
         */
        if (auxstore_boot_discover() != 0 ||
            auxstore_backstore_blocks == 0UL) {
#if DAIMOS_PURE_MRES_ENABLED
                const kword_t *pure = proc_pure_mres_package;
                unsigned int reclaim, service, terminal;

                if (mres_install(pure, &base) != 0)
                        minit_fatal(name);
                reclaim = mres_export(pure, base, 0U);
                service = mres_export(pure, base, 1U);
                terminal = mres_export(pure, base, 2U);
                if (!reclaim || !service || !terminal)
                        minit_fatal(name);
                storage_patch_jump(&proc_swap_reclaim, reclaim);
                storage_patch_jump(&proc_swap_service_one, service);
                storage_patch_jump(&proc_swap_term,
                    terminal);
                /* Transient boot witness: an actual no-BACKSTORE
                 * installation, not merely a linkable PURE package.
                 * No resident KCORE or MRES diagnostic state. */
                minit_diag_loaded((kword_t)SIXBIT("PURE  "));
#endif
                return;
        }
#if DAIMOS_SWAPLESS_ONLY
        /* An actual AUXST1 BACKSTORE is incompatible with this image.
         * Never continue into a missing DISK MRES installation, nor
         * publish physical swap blocks for a nonexistent service.
         */
        minit_fatal(name);
        return;
#endif
        auxstore_post_minits();
        }
#endif
        /* A supported configured disk/drum root always uses the
         * historical disk service. TSFS reaches here only with
         * positively validated BACKSTORE. Unsupported classes
         * fail closed. No per-call compatibility dispatcher.
         */
        if (root != KINIT_ROOT_DTC && root != KINIT_ROOT_DSK &&
            root != KINIT_ROOT_DRM)
                return;
#if !D6FS_FS_ENABLED
        if (root != KINIT_ROOT_DTC)
                return;
#endif
#if !KINIT_TAPE_BOOT
        if (root == KINIT_ROOT_DTC)
                return;
#endif
#if !DAIMOS_SWAPLESS_ONLY
        base = minit_install(name);

        minit_bind(name, base, 0U, &proc_swap_reclaim);
        minit_bind(name, base, 1U, &proc_swap_service_one);
        minit_bind(name, base, 7U, &proc_swap_term);
        minit_bind(name, base, 2U, &backstore_bitmap_words);
        minit_bind(name, base, 3U, &backstore_init);
        minit_bind(name, base, 4U, &backstore_alloc);
        minit_bind(name, base, 5U, &backstore_free);
        minit_bind(name, base, 6U, &backstore_verify_allocated);
        minit_bind(name, base, 8U, &backstore_read_jump);
        minit_bind(name, base, 9U, &backstore_write_jump);
#endif
}

/** Register a resident PI handler and enable its hardware PI level. */
static void
minit_register(kword_t name, unsigned int level, unsigned int handler,
    unsigned int tail)
{
        if (module_pi_register(level, handler, tail) != 0)
                minit_fatal(name);
        minit_pi_enable(level);
}

/** @brief Probe CTY, install its resident driver, and publish console I/O. */
void
cty_minit(void)
{
        kword_t name;
        kword_t st;
        unsigned int base;

        name = (kword_t)SIXBIT("CTY   ");
        minit_cty_cono(CTY_NATIVE_PI_LEVEL);
        st = minit_cty_coni();
        if ((st & CTY_ST_PI_MASK) != CTY_NATIVE_PI_LEVEL) {
                minit_cty_cono(0);
                minit_diag_nodev(name);
                return;
        }
        base = minit_install(name);
        minit_register(name, CTY_NATIVE_PI_LEVEL,
            minit_export(name, base, CTY_X_HANDLER),
            minit_export(name, base, CTY_X_PI_TAIL));
        minit_cty_cono(CTY_NATIVE_PI_LEVEL);
        diag_putchar_addr = minit_export(name, base, CTY_X_PUTCHAR);
        storage_patch_jump(&native_sys_putchar_call, diag_putchar_addr);
        base = minit_export(name, base, CTY_X_GETCHAR);
        module_service_set(MODULE_SERVICE_CTY_GETCHAR, base);
        storage_patch_jump(&native_sys_getchar_call, base);
        mfsdev_present_mark(MONITORFS_DEV_CTY0);
        minit_diag_ok(name);
}

/** @brief Probe the APR line clock and install/publish the resident clock service. */
void
clk_minit(void)
{
        kword_t st;
        unsigned int base;
        kword_t name;

        /* Select the wall-calendar provider exactly once, at boot. The
         * resident gateway is a single JRST and has no probe overhead. */
        clock_pclk_selected = minit_pclk_valid(pclk_time36());

        name = (kword_t)SIXBIT("HZ    ");
        minit_clk_cono((kword_t)CLK_NATIVE_PI_LEVEL | CLK_APR_CO_CLEAR_FLAG |
            CLK_APR_CO_ENABLE);
        st = minit_clk_coni();
        if ((st & CLK_APR_ST_ENABLE) == 0) {
                minit_clk_cono(CLK_APR_CO_DISABLE | CLK_APR_CO_CLEAR_FLAG);
                minit_diag_notok(name);
                return;
        }
        minit_clk_cono(CLK_APR_CO_DISABLE | CLK_APR_CO_CLEAR_FLAG);
        base = minit_install(name);
        clk_pi_handler_addr = minit_export(name, base, CLK_X_HANDLER);
        clk_pi_service_addr = minit_export(name, base, CLK_X_PI_SERVICE);
        minit_register(name, CLK_NATIVE_PI_LEVEL, clk_pi_handler_addr,
            minit_export(name, base, CLK_X_PI_TAIL));
        clk_pi_post_handler_addr = minit_export(name, base,
            CLK_X_POST_HANDLER);
        /* APR and SCLK now share the fixed counter, without an MRES
         * export or a second write in the interrupt hot path. */
        clk_tick_count_addr = (unsigned int)(unsigned long)&wall_clock_ticks;
        clock_apr_installed = 1;
        mfsdev_present_mark(MONITORFS_DEV_CLK0);
        minit_clk_cono((kword_t)CLK_NATIVE_PI_LEVEL | CLK_APR_CO_CLEAR_FLAG |
            CLK_APR_CO_ENABLE);
        minit_diag_hz();
}

/** Bind the hardware calendar only when the transient PCLK probe succeeds. */
void
pclkclock_minit(void)
{
        unsigned int base;
        kword_t name;

        if (!clock_pclk_selected)
                return;
        name = (kword_t)SIXBIT("PCLK  ");
        base = minit_install(name);
        minit_calendar_provider = minit_export(name, base, 0U);
        storage_patch_jump(&native_sys_clock_table_word,
            minit_calendar_provider);
        minit_diag_ok(name);
}

/** Install the software calendar only when no usable PCLK was found.
 * KINIT reclaims the provider choice and installer code at boot completion.
 * The APR clock service is shared with either calendar provider.
 */
void
softclock_minit(void)
{
        unsigned int base;
        kword_t name;

        if (clock_pclk_selected)
                return;
        name = (kword_t)SIXBIT("SCLK  ");
        if (!clock_apr_installed) {
                minit_diag_notok(name);
                return;
        }
        base = minit_install(name);
        minit_calendar_provider = minit_export(name, base, 0U);
        storage_patch_jump(&native_sys_clock_table_word,
            minit_calendar_provider);
        minit_bind(name, base, 1U, &native_sys_settime_call);
        minit_diag_ok(name);
}

#if KINIT_FULL
/** @brief Probe the paper-tape reader and install its resident input service. */
void
ptr_minit(void)
{
        kword_t name;
        unsigned int base;

        name = (kword_t)SIXBIT("PTR   ");
        minit_ptr_cono(PT_NATIVE_PI_LEVEL);
        if ((minit_ptr_coni() & PT_ST_PI_MASK) != PT_NATIVE_PI_LEVEL) {
                minit_ptr_cono(0);
                minit_diag_nodev(name);
                return;
        }
        base = minit_install(name);
        minit_bind(name, base, PTR_X_READ_WORDS, &ptr_read_words_call);
        mfsdev_present_mark(MONITORFS_DEV_PTR0);
        minit_ptr_cono(0);
        minit_diag_ok(name);
}

/** @brief Probe the paper-tape punch and install its resident output service. */
void
ptp_minit(void)
{
        kword_t name;
        unsigned int base;

        name = (kword_t)SIXBIT("PTP   ");
        minit_ptp_cono(PT_NATIVE_PI_LEVEL);
        if ((minit_ptp_coni() & PT_ST_PI_MASK) != PT_NATIVE_PI_LEVEL) {
                minit_ptp_cono(0);
                minit_diag_nodev(name);
                return;
        }
        base = minit_install(name);
        minit_bind(name, base, PTP_X_WRITE_WORDS, &ptp_write_words_call);
        mfsdev_present_mark(MONITORFS_DEV_PTP0);
        minit_ptp_cono(0);
        minit_diag_ok(name);
}

/** @brief Probe the synchronous line printer and publish its resident entry. */
void
lpt_minit(void)
{
        kword_t name;
        kword_t st;
        unsigned int base;
        unsigned int service;
        name = (kword_t)SIXBIT("LPT   ");
        /* No PI level is needed by the small synchronous driver.  DONE is
         * software-settable on the PDP-6/SIMH interface and primes DATAO. */
        minit_lpt_cono(LPT_ST_DONE);
        st = minit_lpt_coni();
        if ((st & LPT_ST_DONE) == 0UL) {
                minit_lpt_cono(0);
                minit_diag_nodev(name);
                return;
        }
        base = minit_install(name);
        service = minit_export(name, base, LPT_X_PUTCHAR);
        storage_patch_jump(&lpt_putchar_jump, service);
        service = minit_export(name, base, LPT_X_WRITE_S6REC);
        storage_patch_jump(&lpt_write_s6rec_call, service);
        mfsdev_present_mark(MONITORFS_DEV_LPT0);
        minit_diag_ok(name);
}

/** @brief Probe the card reader, install its MRES, and register its PI handler. */
void
cr_minit(void)
{
        kword_t name;
        kword_t st;
        unsigned int base;

        name = (kword_t)SIXBIT("CR    ");
        minit_cr_cono(CR_CO_CLR_READER);
        minit_cr_cono((kword_t)CARD_NATIVE_PI_LEVEL | CR_CO_CLR_DRDY |
            CR_CO_CLR_END_CARD | CR_CO_CLR_DATA_MISS);
        st = minit_cr_coni();
        if ((st & CR_ST_PI_MASK) != CARD_NATIVE_PI_LEVEL) {
                minit_cr_cono(CR_CO_CLR_READER);
                minit_diag_nodev(name);
                return;
        }
        if ((st & CR_ST_TROUBLE) != 0) {
                minit_cr_cono(CR_CO_CLR_READER);
                minit_diag_notok(name);
                return;
        }
        base = minit_install(name);
        minit_bind(name, base, CR_X_READ_WORDS, &cr_read_words_call);
        mfsdev_present_mark(MONITORFS_DEV_CR0);
        minit_cr_cono(CR_CO_CLR_DRDY | CR_CO_CLR_END_CARD |
            CR_CO_CLR_DATA_MISS);
        minit_diag_ok(name);
}

/** @brief Probe the card punch, install its MRES, and register its PI handler. */
void
cp_minit(void)
{
        kword_t name;
        kword_t st;
        unsigned int base;

        name = (kword_t)SIXBIT("CP    ");
        minit_cp_cono((kword_t)CARD_NATIVE_PI_LEVEL | CP_CO_CLR_PUNCH);
        st = minit_cp_coni();
        if ((st & CP_ST_PI_MASK) != CARD_NATIVE_PI_LEVEL) {
                minit_cp_cono(CP_CO_CLR_PUNCH);
                minit_diag_nodev(name);
                return;
        }
        if ((st & (CP_ST_ERROR | CP_ST_TROUBLE)) != 0) {
                minit_cp_cono(CP_CO_CLR_PUNCH);
                minit_diag_notok(name);
                return;
        }
        base = minit_install(name);
        minit_bind(name, base, CP_X_WRITE_WORDS, &cp_write_words_call);
        mfsdev_present_mark(MONITORFS_DEV_CP0);
        minit_cp_cono(CP_CO_CLR_PUNCH);
        minit_diag_ok(name);
}


#endif

/** @brief Probe DCS terminal hardware and publish resident character I/O. */
void
dcs_minit(void)
{
        kword_t name;
        kword_t st;
        unsigned int base;

        name = (kword_t)SIXBIT("DCS   ");
        minit_dcs_cono((kword_t)DCS_NATIVE_PI_LEVEL);
        st = minit_dcs_coni();
        minit_dcs_cono(0);
        if ((st & DCS_PI_MASK) != DCS_NATIVE_PI_LEVEL) {
                minit_diag_nodev(name);
                return;
        }
        base = minit_install(name);
        minit_register(name, DCS_NATIVE_PI_LEVEL,
            minit_export(name, base, DCS_X_HANDLER),
            minit_export(name, base, DCS_X_PI_TAIL));
        module_service_set(MODULE_SERVICE_DCS_GETCHAR,
            minit_export(name, base, DCS_X_GETCHAR));
        module_service_set(MODULE_SERVICE_DCS_PUTCHAR,
            minit_export(name, base, DCS_X_PUTCHAR));
        mfsdev_present_mark(MONITORFS_DEV_DCS0);
        minit_dcs_cono(0);
        minit_diag_ok(name);
}

/** @brief Probe GE terminal input/output interfaces and publish resident I/O. */
void
ge_minit(void)
{
        kword_t name;
        kword_t ist;
        kword_t ost;
        unsigned int base;

        name = (kword_t)SIXBIT("GE    ");
        minit_gtyi_cono((kword_t)GE_NATIVE_PI_LEVEL);
        ist = minit_gtyi_coni();
        minit_gtyi_cono(0);
        minit_gtyo_cono((kword_t)GE_NATIVE_PI_LEVEL);
        ost = minit_gtyo_coni();
        minit_gtyo_cono(0);
        if ((ist & GTYI_PI_MASK) != GE_NATIVE_PI_LEVEL &&
            (ost & GTYO_PI_MASK) != GE_NATIVE_PI_LEVEL) {
                minit_diag_nodev(name);
                return;
        }
        if ((ist & GTYI_PI_MASK) != GE_NATIVE_PI_LEVEL ||
            (ost & GTYO_PI_MASK) != GE_NATIVE_PI_LEVEL) {
                minit_diag_notok(name);
                return;
        }

        base = minit_install(name);
        minit_register(name, GE_NATIVE_PI_LEVEL,
            minit_export(name, base, GE_X_HANDLER),
            minit_export(name, base, GE_X_PI_TAIL));

        module_service_set(MODULE_SERVICE_GE_GETCHAR,
            minit_export(name, base, GE_X_GETCHAR));
        module_service_set(MODULE_SERVICE_GE_PUTCHAR,
            minit_export(name, base, GE_X_PUTCHAR));
        mfsdev_present_mark(MONITORFS_DEV_GE0);
        minit_gtyi_cono(0);
        minit_gtyo_cono((kword_t)GTYO_CO_FROB);
        minit_diag_ok(name);
}

extern kword_t minit_dpy_banner_words[];
extern kword_t minit_dpy_banner_words_end[];

#if KINIT_FULL
/** @brief Probe the display and install its low-priority refresh service. */
void
dpy_minit(void)
{
        kword_t name;
        kword_t st;
        kword_t probe;
        unsigned int base;
        unsigned int handler;
        unsigned int clock_handler;
        unsigned int address;

        name = (kword_t)SIXBIT("DPY   ");
        probe = (kword_t)DPY_NATIVE_PI_LEVEL |
            ((kword_t)DPY_PROBE_SPEC_PI << DPY_SPEC_PI_SHIFT);
        minit_dpy_cono(probe);
        st = minit_dpy_coni();
        minit_dpy_cono(0);
        if ((st & (DPY_DATA_PI_MASK | DPY_SPEC_PI_MASK)) == 0) {
                minit_diag_nodev(name);
                return;
        }
        if ((st & DPY_DATA_PI_MASK) != DPY_NATIVE_PI_LEVEL ||
            ((st & DPY_SPEC_PI_MASK) >> DPY_SPEC_PI_SHIFT) !=
            DPY_PROBE_SPEC_PI) {
                minit_diag_notok(name);
                return;
        }

        minit_dpy_cono(DPY_CO_INIT);
        minit_dpy_cono(0);
        base = minit_install(name);
        handler = minit_export(name, base, DPY_X_HANDLER);
        clock_handler = minit_export(name, base, DPY_X_CLOCK_HANDLER);
        module_service_set(MODULE_SERVICE_DPY_PUTCHAR,
            minit_export(name, base, DPY_X_PUTCHAR));
        address = minit_export(name, base, DPY_X_WRITE_WORDS);
        storage_patch_jump(&dpy_close_words_call, address);
        storage_patch_jump(&dpy_write_words_call, address);
        address = minit_export(name, base, DPY_X_BANNER_INIT);
        if (minit_dpy_banner_words_end - minit_dpy_banner_words != 5 ||
            kinit_call18_1(address,
            (kword_t)(unsigned long)minit_dpy_banner_words) != 0)
                minit_fatal(name);
        address = minit_export(name, base, DPY_X_CLK_TICK_LOAD);
        if (clk_tick_count_addr != 0U)
                storage_patch_jump((kword_t *)(unsigned long)address,
                    clk_tick_count_addr);

        /* ITS-style Type-340 data channel.  PI7's even low-core vector is a
         * relocated BLKO directly against the DPY IOWD.  PDP-6 BLKO count
         * overflow selects the odd vector word, which JSRs directly to the
         * DPY package's private stackless completion entry.  Avoid the generic
         * PI7 prologue here: BLKO overflow is part of the data-channel vector
         * protocol, not an ordinary handler-table interrupt.  PI7 is therefore
         * DPY-exclusive while the display is installed. */
        address = minit_export(name, base, DPY_X_REFRESH_IOWD);
        storage_patch_jump(&minit_dpy_blko_template, address);
        *(kword_t *)(unsigned long)000056 = minit_dpy_blko_template;
        *(kword_t *)(unsigned long)000057 = (kword_t)0264000000000UL |
            (kword_t)(handler & KINIT_HALF_MASK);
        dpy_pi7_reserved = 1U;
        minit_pi_enable(DPY_NATIVE_PI_LEVEL);
        if (clk_pi_post_handler_addr != 0U)
                storage_patch_jump(
                    (kword_t *)(unsigned long)clk_pi_post_handler_addr,
                    clock_handler);

        mfsdev_present_mark(MONITORFS_DEV_DPY0);
        minit_dpy_cono((kword_t)DPY_NATIVE_PI_LEVEL);
        minit_diag_ok(name);
}

#endif

/* Resolve every required export even when its optional service is absent.
 * This retains the original package ABI failure check and patch order. */
static void
minit_tty_bind(unsigned int base, unsigned int index,
    unsigned int target)
{
        unsigned int address;

        address = minit_export((kword_t)SIXBIT("TTY   "), base, index);
        if (target != 0U)
                storage_patch_module_jump(base,
                    (kword_t *)(unsigned long)address, target);
}

/** @brief Bind the TTY multiplexer to installed terminal input/output services. */
void
tty_minit(void)
{
        kword_t name;
        unsigned int base;
        unsigned int cty_putchar;
        unsigned int dcs_putchar;
        unsigned int ge_putchar;
        unsigned int cty_getchar;
        unsigned int dcs_getchar;
        unsigned int ge_getchar;
        unsigned int dpy_putchar;
        unsigned int service;

        name = (kword_t)SIXBIT("TTY   ");
        cty_putchar = diag_putchar_addr;
        dcs_putchar = module_service_get(MODULE_SERVICE_DCS_PUTCHAR);
        ge_putchar = module_service_get(MODULE_SERVICE_GE_PUTCHAR);
        cty_getchar = module_service_get(MODULE_SERVICE_CTY_GETCHAR);
        dcs_getchar = module_service_get(MODULE_SERVICE_DCS_GETCHAR);
        ge_getchar = module_service_get(MODULE_SERVICE_GE_GETCHAR);
        dpy_putchar = module_service_get(MODULE_SERVICE_DPY_PUTCHAR);
        if (cty_putchar == 0U && dcs_putchar == 0U && ge_putchar == 0U &&
            cty_getchar == 0U && dcs_getchar == 0U && ge_getchar == 0U) {
                minit_diag_nodev(name);
                return;
        }

        base = minit_install(name);
        minit_tty_bind(base, TTY_X_CTY_PUTCHAR_ADDR, cty_putchar);
        minit_tty_bind(base, TTY_X_DCS_PUTCHAR_ADDR, dcs_putchar);
        minit_tty_bind(base, TTY_X_GE_PUTCHAR_ADDR, ge_putchar);
        minit_tty_bind(base, TTY_X_CTY_GETCHAR_ADDR, cty_getchar);
        minit_tty_bind(base, TTY_X_DCS_GETCHAR_ADDR, dcs_getchar);
        minit_tty_bind(base, TTY_X_GE_GETCHAR_ADDR, ge_getchar);
        minit_tty_bind(base, TTY_X_DPY_PUTCHAR_ADDR, dpy_putchar);

        service = minit_export(name, base, TTY_X_PUTCHAR);
        storage_patch_jump(&native_sys_putchar_call, service);
        service = minit_export(name, base, TTY_X_GETCHAR);
        storage_patch_jump(&native_sys_getchar_call, service);
        service = minit_export(name, base, TTY_X_WRITE_S6REC);
        storage_patch_jump(&tty_write_s6rec_call, service);
        service = minit_export(name, base, TTY_X_READ_S6REC);
        storage_patch_jump(&tty_read_s6rec_call, service);
        if (dpy_putchar != 0U && cty_getchar != 0U) {
                service = minit_export(name, base, TTY_X_TTYDPY_PUTCHAR);
                storage_patch_jump(&ttydpy_putchar_call, service);
                service = minit_export(name, base, TTY_X_TTYDPY_GETCHAR);
                storage_patch_jump(&ttydpy_getchar_call, service);
                mfsdev_present_mark(MONITORFS_DEV_TTYDPY0);
        }
        minit_bind(name, base, TTY_X_SYS_GETCHAR,
            &native_sys_getchar_policy);
        minit_bind(name, base, TTY_X_SYS_PUTCHAR,
            &native_sys_putchar);
        mfsdev_present_mark(MONITORFS_DEV_TTY0);
        minit_diag_loaded(name);
}

extern kword_t minit_wcnsls_banner_glyphs[];
extern kword_t minit_wcnsls_banner_glyphs_end[];

#if KINIT_FULL
/** @brief Plot the set dots of one packed 5-by-7 boot glyph at the specified horizontal origin. */
static void
minit_wcnsls_glyph(kword_t glyph, unsigned int x)
{
        unsigned int row;
        unsigned int col;
        unsigned int bit;

        for (row = 0U; row < 7U; ++row) {
                for (col = 0U; col < 5U; ++col) {
                        bit = 34U - row * 5U - col;
                        if (((glyph >> bit) & 1UL) != 0)
                                minit_wcnsls_plot(WCNSLS_COORD(
                                    x + col * 7U, 0330U - row * 7U));
                }
        }
}

/** @brief Select green Spacewar output and render the boot glyph run with fixed horizontal advance. */
static void
minit_wcnsls_banner(void)
{
        kword_t *glyph;
        unsigned int x;

        minit_wcnsls_cono(WCNSLS_CO_SPACEWAR | WCNSLS_CO_GREEN_FULL);
        x = 025U;
        for (glyph = minit_wcnsls_banner_glyphs;
            glyph != minit_wcnsls_banner_glyphs_end; ++glyph) {
                minit_wcnsls_glyph(*glyph, x);
                x += 42U;
        }
}

/** @brief Probe WCNSLS, install its resident service, and emit the boot banner. */
void
wcnsls_minit(void)
{
        kword_t name;
        unsigned int base;

        name = (kword_t)SIXBIT("WCNSLS");
        /* The real switch register is active-low in its unused bits; the
         * null-device path returns an all-zero DATAI. */
        minit_wcnsls_cono(WCNSLS_CO_SPACEWAR);
        if (minit_wcnsls_datai() == 0UL) {
                minit_diag_nodev(name);
                return;
        }
        base = minit_install(name);
        minit_bind(name, base, WCNSLS_X_READ_WORDS, &wcnsls_read_words_call);
        minit_bind(name, base, WCNSLS_X_WRITE_WORDS, &wcnsls_write_words_call);
        mfsdev_present_mark(MONITORFS_DEV_WCNSLS);
        minit_wcnsls_banner();
        minit_diag_loaded(name);
}

/** @brief Probe OCNSLS and install/publish its resident read service. */
void
ocnsls_minit(void)
{
        kword_t name;
        unsigned int base;

        name = (kword_t)SIXBIT("OCNSLS");
        base = minit_install(name);
        (void)minit_export(name, base, OCNSLS_X_READ);
        mfsdev_present_mark(MONITORFS_DEV_OCNSLS);
        minit_diag_loaded(name);
}

#endif

/** @brief Replace only the right-half address field of a resident instruction word. */
static void
storage_patch_jump(kword_t *word, unsigned int address)
{
        *word = (*word & ~((kword_t)KINIT_HALF_MASK)) |
            (kword_t)(address & KINIT_HALF_MASK);
}

/** @brief Patch an already relocated module instruction's absolute target address. */
static void
storage_patch_module_jump(unsigned int base, kword_t *word,
    unsigned int address)
{
        (void)base;
        storage_patch_jump(word, address);
}

/** @brief Register both Type-136 PI router handlers only once during KINIT. */
static void
storage_register_router(kword_t name)
{
        if (storage_router_registered != 0U)
                return;
        minit_register(name, STORAGE_NATIVE_PI_LEVEL,
            (unsigned int)(unsigned long)&storage_pi_handler, 0U);
        minit_register(name, STORAGE_DCT_PI_LEVEL,
            (unsigned int)(unsigned long)&storage_dct_handler, 0U);
        storage_router_registered = 1U;
}

/** @brief Install each disk or shared tape MRES once, bind its PI entries and cache its resident base. */
static unsigned int
storage_install(unsigned int kind, kword_t name)
{
        unsigned int base;
        unsigned int pi;
        unsigned int dct;

        storage_register_router(name);
        if (kind == 2U) {
                if (dsk_mres_base != 0U)
                        return dsk_mres_base;
                base = minit_install(name);
                pi = minit_export(name, base, DSK_X_HANDLER);
                dct = minit_export(name, base, DSK_X_DCT_HANDLER);
                storage_patch_jump(&storage_pi_dsk_jump, pi);
                storage_patch_jump(&storage_dct_dsk_jump, dct);
                dsk_mres_base = base;
                return base;
        }
        if (tape_mres_base != 0U)
                return tape_mres_base;
        base = minit_install(name);
        pi = minit_export(name, base, TAPE_X_HANDLER);
        dct = minit_export(name, base, TAPE_X_DCT_HANDLER);
        storage_patch_jump(&storage_pi_tape_jump, pi);
        storage_patch_jump(&storage_dct_tape_jump, dct);
        minit_bind(name, base, TAPE_X_WATCHDOG, &storage_clock_tape_jump);
        tape_mres_base = base;
        return base;
}

/** @brief Shared Type-136 DTC/MTC/DSK probe/install path selected by kind. */
void
storage_minit(unsigned int kind, kword_t name)
{
        kword_t st;
        unsigned int base;

        st = minit_storage_probe(kind);
        if ((st & STORAGE_ST_PI_MASK) != STORAGE_NATIVE_PI_LEVEL) {
                minit_diag_nodev(name);
                return;
        }
        base = storage_install(kind, name);
        if (kind == 0U) {
                module_service_set(MODULE_SERVICE_DTC_READ_BLOCK,
                    minit_export(name, base, TAPE_X_DTC_READ_BLOCK));
                minit_bind(name, base, TAPE_X_SYS_READ, &sys_dtc_read_block_jump);
                module_service_set(MODULE_SERVICE_DTC_WRITE_BLOCK,
                    minit_export(name, base, TAPE_X_DTC_WRITE_BLOCK));
                minit_bind(name, base, TAPE_X_SYS_WRITE, &sys_dtc_write_block_jump);
                mfsdev_present_mark(MONITORFS_DEV_DTC0);
        } else if (kind == 1U) {
                unsigned int mtc_service;

                mtc_service = minit_export(name, base, TAPE_X_MTC_SERVICE);
                storage_patch_jump(&sys_mtc_call_1, mtc_service);
                minit_bind(name, base, TAPE_X_SYS_MTC,
                    &sys_mtc_ops);
                mfsdev_present_mark(MONITORFS_DEV_MTC0);
        } else {
                {
                        unsigned int read_service;
                        unsigned int write_service;

                        read_service = minit_export(name, base,
                            DSK_X_READ_SECTOR);
                        write_service = minit_export(name, base,
                            DSK_X_WRITE_SECTOR);
                        storage_patch_jump(&dsk270_read_call, read_service);
                        storage_patch_jump(&dsk270_write_jump, write_service);
                        module_service_set(MODULE_SERVICE_DSK_READ_SECTOR,
                            read_service);
                        module_service_set(MODULE_SERVICE_DSK_WRITE_SECTOR,
                            write_service);
                        minit_bind(name, base, DSK_X_WATCHDOG, &storage_clock_dsk_jump);
                        mfsdev_present_mark(MONITORFS_DEV_DSK0);
                }
        }
        minit_diag_ok(name);
}

#if KINIT_DRM_ENABLED
/** @brief Probe Type-167/236 drum hardware and install resident block I/O. */
void
drm236_minit(void)
{
        kword_t name;
        kword_t st;
        unsigned int base;
        unsigned int handler;
        unsigned int read_service;
        unsigned int write_service;

#ifdef DAIMOS_KA10
        name = (kword_t)SIXBIT("RM10  ");
#else
        name = (kword_t)SIXBIT("DRM236");
#endif
        st = minit_drm236_probe();
        if ((st & DRM_PI_MASK) != DRM_PROBE_PI) {
                minit_diag_nodev(name);
                return;
        }
        base = minit_install(name);
        handler = minit_export(name, base, DRM_X_HANDLER);
        read_service = minit_export(name, base, DRM_X_READ_BLOCK);
        write_service = minit_export(name, base, DRM_X_WRITE_BLOCK);
        minit_register(name, DRM_NATIVE_PI_LEVEL, handler, 0U);
        storage_patch_jump(&drm236_read_call, read_service);
        storage_patch_jump(&drm236_write_jump, write_service);
        minit_bind(name, base, DRM_X_WATCHDOG, &storage_clock_drm_jump);
        module_service_set(MODULE_SERVICE_DRM_READ_BLOCK, read_service);
        module_service_set(MODULE_SERVICE_DRM_WRITE_BLOCK, write_service);
        mfsdev_present_mark(MONITORFS_DEV_DRM0);
        minit_diag_ok(name);
}

#endif /* KINIT_DRM_ENABLED */

#if KINIT_FULL
/** @brief Install the MEMFS resident service when the package is available. */
void
memfs_minit(void)
{
        kword_t name;
        unsigned int base;

        name = (kword_t)SIXBIT("MEMFS ");
        base = minit_install(name);
        storage_patch_module_jump(base, (kword_t *)(unsigned long)
            minit_export(name, base, 4U), minit_clock_target());
        storage_patch_module_jump(base, (kword_t *)(unsigned long)
            minit_export(name, base, 5U), minit_clock_target());
        {
                unsigned int service;

                service = minit_export(name, base, 0U);
                storage_patch_jump(&fs_memfs_service_jump, service);
                minit_bind(name, base, 1U, &sys_memfs_usage_call);
                minit_bind(name, base, 2U, &memfs_reclaim_call);
                minit_bind(name, base, 3U, &memfs_shutdown_call);
        }
        minit_diag_loaded(name);
}

#endif /* KINIT_FULL: drum and MEMFS */

#if KINIT_TAPE_BOOT
/** @brief Install DTFS after DECtape block services are available. */
void
dtfs_minit(void)
{
        kword_t name;
        unsigned int base;
        unsigned int read_addr;
        unsigned int write_addr;
        unsigned int state_addr;

        /* DTFS and TSFS currently share one package.  Only DECtape-root
         * configurations install it; D6FS-rooted systems will use future
         * userspace DECtape tools instead of keeping either provider resident. */
        if (root_select_class() != KINIT_ROOT_DTC)
                return;

        name = (kword_t)SIXBIT("DTFS  ");
        read_addr = module_service_get(MODULE_SERVICE_DTC_READ_BLOCK);
        write_addr = module_service_get(MODULE_SERVICE_DTC_WRITE_BLOCK);
        if (read_addr == 0U || write_addr == 0U)
                return;
        base = minit_install(name);
        {
                unsigned int service;

                service = minit_export(name, base, 0U);
                storage_patch_jump(&fs_dtfs_service_jump, service);
                state_addr = minit_export(name, base, 1U);
                storage_patch_module_jump(base,
                    (kword_t *)(unsigned long)state_addr, read_addr);
                state_addr = minit_export(name, base, 2U);
                storage_patch_module_jump(base,
                    (kword_t *)(unsigned long)state_addr, write_addr);
                minit_bind(name, base, 3U, &sys_dtfs_mount_jump);
                minit_bind(name, base, 4U, &fs_tsfs_service_jump);
                dtfs_runtime_dir_ptr = (kword_t *)(unsigned long)
                    minit_export(name, base, 5U);
                *dtfs_runtime_dir_ptr = 0UL;
        }
        minit_diag_loaded(name);
}

/** @brief Finish DTFS runtime bindings after all MINITs have run. */
void
dtfs_post_minits(void)
{
        kword_t cache_base;

        if (dtfs_runtime_dir_ptr == 0)
                return;
        if (mm_alloc(0200UL, MM_TYPE_KERNEL_DYNAMIC, DTFS_CACHE_MM_OWNER,
            MM_ALLOC_LOW, &cache_base) != MM_OK)
                kinit_halt();
        *dtfs_runtime_dir_ptr = cache_base;
}

#endif /* KINIT_TAPE_BOOT */

static int
root_block_services(unsigned int *readp, unsigned int *writep)
{
        if (readp == 0 || writep == 0)
                return -1;
#if KINIT_FULL
        if (root_select_class() == KINIT_ROOT_DRM) {
                if (module_service_get(MODULE_SERVICE_DRM_READ_BLOCK) == 0U ||
                    module_service_get(MODULE_SERVICE_DRM_WRITE_BLOCK) == 0U)
                        return -1;
                *readp = (unsigned int)(unsigned long)&drm236_read_block;
                *writep = (unsigned int)(unsigned long)&drm236_write_block;
                return 0;
        }
#endif
        if (module_service_get(MODULE_SERVICE_DSK_READ_SECTOR) == 0U ||
            module_service_get(MODULE_SERVICE_DSK_WRITE_SECTOR) == 0U)
                return -1;
        *readp = (unsigned int)(unsigned long)&dsk270_read_sector;
        *writep = (unsigned int)(unsigned long)&dsk270_write_sector;
        return 0;
}

/** @brief Select root block services and install the blockset abstraction. */
#if BLOCKSET_FS_ENABLED
void
blockset_minit(void)
{
        kword_t name;
        kword_t super_a;
        kword_t super_b;
        unsigned int base;
        unsigned int members;
        unsigned int service;
        unsigned int read_addr;
        unsigned int write_addr;

        name = (kword_t)SIXBIT("BSET  ");
        members = blockset_boot_member_count_hint();
        if (members == 0U)
                return;
        if (root_block_services(&read_addr, &write_addr) != 0) {
                minit_diag_nodrv(name);
                return;
        }
        if (members > 1U) {
                base = minit_install(name);
                service = minit_export(name, base, 0U);
                blockset_state_addr = minit_export(name, base, 1U);
                blockset_read_addr = minit_export(name, base, 2U);
                blockset_write_addr = minit_export(name, base, 3U);
                storage_patch_module_jump(base, (kword_t *)(unsigned long)
                    minit_export(name, base, 4U), read_addr);
                storage_patch_module_jump(base, (kword_t *)(unsigned long)
                    minit_export(name, base, 5U), write_addr);
                storage_patch_jump(&blockset_runtime_service_call, service);
                module_service_set(MODULE_SERVICE_BLOCKSET, service);
                minit_diag_loaded(name);
        }
        /* Discover/configure now, while BADMAP's later MINIT can still inspect
         * the validated physical layout before D6FS is installed. */
        (void)blockset_boot_discover(&super_a, &super_b);
}
#endif

#if KINIT_FULL
/** Discover raw auxiliary backing after all block drivers are resident. */
void
auxstore_minit(void)
{
        (void)auxstore_boot_discover();
#if DAIMOS_SWAPLESS_ONLY
        /* Full-profile AUXSTORE rediscovers for LOGSTORE setup. A
         * positive descriptor appearing on this later probe must
         * also fail closed before any backing is published.
         */
        if (auxstore_backstore_blocks != 0UL) {
                minit_fatal((kword_t)SIXBIT("SWAP  "));
                return;
        }
#endif
        if (auxstore_logstore_blocks != 0UL) {
                logstore_boot_configure(auxstore_logstore_start,
                    auxstore_logstore_blocks);
        }
}

/** @brief Install runtime logstore over the selected writable block backend. */
void
logstore_minit(void)
{
        struct logstore recovered;
        kword_t *state;
        kword_t base_block;
        kword_t blocks;
        kword_t tail;
        kword_t packed;
        kword_t name;
        unsigned int base;
        unsigned int members;
        unsigned int read_addr;
        unsigned int write_addr;
        unsigned int service;
        unsigned int unit;

        if (logstore_boot_blocks() < 3UL)
                return;
        if (logstore_recover(&recovered, kinit_block_scratch) != 0) {
                minit_diag_notok((kword_t)SIXBIT("LOGSTR"));
                return;
        }
        members = blockset_boot_member_count_hint();
        if (auxstore_logstore_blocks == 0UL && members == 0U)
                return;
        name = (kword_t)SIXBIT("LOGSTR");
        base = minit_install(name);
        service = minit_export(name, base, LOGSTORE_X_DISPATCH);
        state = (kword_t *)(unsigned long)minit_export(name, base,
            LOGSTORE_X_STATE);
        if (auxstore_logstore_blocks != 0UL) {
                if (auxstore_kind == AUXSTORE_KIND_DRM) {
                        /* v1484: LOGSTORE's direct call site supplies the
                         * public (unit, block, buffer) ABI. The raw MRES
                         * service instead consumes (group-address, buffer).
                         * Passing it a physical block as AC2 made the
                         * DRM DMA write KCORE text to drum block zero. */
                        if (module_service_get(
                            MODULE_SERVICE_DRM_READ_BLOCK) == 0U ||
                            module_service_get(
                            MODULE_SERVICE_DRM_WRITE_BLOCK) == 0U)
                                minit_fatal(name);
                        read_addr = (unsigned int)(unsigned long)
                            &drm236_read_block;
                        write_addr = (unsigned int)(unsigned long)
                            &drm236_write_block;
                } else {
                        if (module_service_get(
                            MODULE_SERVICE_DSK_READ_SECTOR) == 0U ||
                            module_service_get(
                            MODULE_SERVICE_DSK_WRITE_SECTOR) == 0U)
                                minit_fatal(name);
                        read_addr = (unsigned int)(unsigned long)
                            &dsk270_read_sector;
                        write_addr = (unsigned int)(unsigned long)
                            &dsk270_write_sector;
                }
                state[0] = 0UL;
                packed = ((kword_t)(auxstore_unit + 1U) << 18U) |
                    auxstore_logstore_start;
        } else if (members == 1U) {
                if (!blockset_boot_member(0U, &unit, &base_block, &blocks,
                    &tail) || root_block_services(&read_addr, &write_addr) != 0)
                        minit_fatal(name);
                packed = ((kword_t)(unit + 1U) << 18) | base_block;
                state[0] = logstore_boot_start_block();
        } else {
                if (blockset_read_addr == 0U || blockset_write_addr == 0U)
                        minit_fatal(name);
                read_addr = blockset_read_addr;
                write_addr = blockset_write_addr;
                packed = 0UL;
                state[0] = logstore_boot_start_block();
        }
        state[1] = logstore_boot_blocks();
        state[2] = recovered.next_sequence;
        state[3] = ((kword_t)recovered.capacity << 18) |
            (kword_t)recovered.next_slot;
        state[4] = packed;
        state[5] = 0UL;
        state[6] = 0UL;
        storage_patch_module_jump(base,
            (kword_t *)(unsigned long)minit_export(name, base,
            LOGSTORE_X_READ_CALL), read_addr);
        storage_patch_module_jump(base,
            (kword_t *)(unsigned long)minit_export(name, base,
            LOGSTORE_X_DIRECT_READ), read_addr);
        storage_patch_module_jump(base,
            (kword_t *)(unsigned long)minit_export(name, base,
            LOGSTORE_X_WRITE_JUMP), write_addr);
        storage_patch_jump(&sys_logstore_call_0, service);
        storage_patch_jump(&sys_logstore_call_1, service);
        minit_bind(name, base, LOGSTORE_X_SYS_OPS,
            &sys_logstore_ops);
        minit_diag_loaded(name);
}
#endif

#if KINIT_BADMAP

/** @brief Install bad-block translation state over the selected block backend. */
void
badmap_minit(void)
{
        kword_t name;
        kword_t base_block;
        kword_t blocks;
        kword_t tail;
        kword_t *entries;
        kword_t *state;
        unsigned int base;
        unsigned int count;
        unsigned int i;
        unsigned int members;
        unsigned int unit;
        unsigned int read_addr;
        unsigned int write_addr;
        unsigned int service;

        count = blockset_boot_badmap_count();
        if (count == 0U)
                return;
        entries = blockset_boot_badmap_staged();
        if (blockset_boot_badmap_load(entries, count) != 0) {
                minit_diag_notok((kword_t)SIXBIT("BADMAP"));
                return;
        }
        name = (kword_t)SIXBIT("BADMAP");
        members = blockset_boot_member_count_hint();
        base = minit_install(name);
        service = minit_export(name, base, 0U);
        state = (kword_t *)(unsigned long)minit_export(name, base, 1U);
        badmap_runtime_state = state;
        blockset_read_addr = minit_export(name, base, 2U);
        blockset_write_addr = minit_export(name, base, 3U);
        if (root_block_services(&read_addr, &write_addr) != 0) {
                minit_diag_nodrv(name);
                return;
        }
        storage_patch_module_jump(base, (kword_t *)(unsigned long)
            minit_export(name, base, 4U), read_addr);
        storage_patch_module_jump(base, (kword_t *)(unsigned long)
            minit_export(name, base, 5U), write_addr);
        state[0] = (kword_t)count;
        /* KINIT staging is valid through module_run_minits().  The post-MINIT
         * finalizer copies these words into managed runtime storage only after
         * the packed permanent MRES block is complete. */
        state[1] = (kword_t)(unsigned long)entries;
        state[2] = (kword_t)members;
        for (i = 0U; i < members; ++i) {
                if (!blockset_boot_member(i, &unit, &base_block, &blocks, &tail)) {
                        minit_diag_notok(name);
                        return;
                }
                state[3U + i] = (kword_t)unit;
                if (i == 0U && members == 1U) {
                        state[7] = base_block;
                        state[8] = blocks + tail;
                }
        }
        if (members > 1U)
                storage_patch_module_jump(base, (kword_t *)(unsigned long)
                    minit_export(name, base, 6U),
                    module_service_get(MODULE_SERVICE_BLOCKSET));
        storage_patch_jump(&blockset_runtime_service_call, service);
        module_service_set(MODULE_SERVICE_BLOCKSET, service);
        minit_diag_loaded(name);
}

/** @brief Publish final badmap/blockset bindings after storage MINIT completion. */
void
badmap_post_minits(void)
{
        kword_t table_base;
        kword_t *dst;
        kword_t *src;
        unsigned int count;
        unsigned int i;

        if (badmap_runtime_state == 0)
                return;
        count = (unsigned int)badmap_runtime_state[0];
        src = (kword_t *)(unsigned long)badmap_runtime_state[1];
        if (badmap_runtime_state[2] != 1UL || badmap_runtime_state[3] != 0UL ||
            badmap_runtime_state[7] == 0UL || badmap_runtime_state[8] == 0UL)
                minit_diag_notok((kword_t)SIXBIT("BMGEO "));
        if (count == 0U || src == 0 ||
            mm_alloc((kword_t)count, MM_TYPE_KERNEL_DYNAMIC, BADMAP_MM_OWNER,
            MM_ALLOC_LOW, &table_base) != MM_OK)
                kinit_halt();
        dst = (kword_t *)(unsigned long)table_base;
        {
                kword_t first_word;
                first_word = src[0];
        /* mm_alloc() does not alter payload words.  Copy overlap-safely because
         * the newly allocated low extent may cover the reclaimable KINIT
         * staging block itself. */
        if (dst > src && dst < src + count) {
                i = count;
                while (i != 0U) {
                        --i;
                        dst[i] = src[i];
                }
        } else {
                for (i = 0U; i < count; ++i)
                        dst[i] = src[i];
        }
                if (dst[0] != first_word)
                        minit_diag_notok((kword_t)SIXBIT("BMTBL "));
        }
        badmap_runtime_state[1] = table_base;
}
#endif

/** @brief Install D6FS over blockset and create the boot-root reader state. */
#if D6FS_FS_ENABLED
void
d6fs_minit(void)
{
        kword_t name;
        kword_t backing_ops;
        unsigned int base;
        unsigned int members;
        unsigned int read_addr;
        unsigned int write_addr;
        unsigned int callback_read;
    unsigned int callback_write;

    /* In a mixed auto-root image, TSFS may be selected despite a present
     * disk/drum.  Those controllers provide auxiliary backing only: never
     * load the D6FS filesystem into a TSFS-root kernel.  Dedicated ROOT=tape
     * builds omit this MINIT and its MRES package entirely. */
#if KINIT_FULL
        if (root_select_class() == KINIT_ROOT_DTC)
                return;
#endif

    name = (kword_t)SIXBIT("D6FS  ");
        members = blockset_boot_member_count_hint();
        if (members == 0U)
                return;
        if (blockset_read_addr != 0U || blockset_write_addr != 0U) {
                /* BLOCKSET and optional BADMAP publish the logical backing
                 * callbacks here.  A singleton without either package keeps
                 * the direct DSK path and pays no resident dispatch cost. */
                read_addr = blockset_read_addr;
                write_addr = blockset_write_addr;
        } else if (members == 1U) {
                if (root_block_services(&read_addr, &write_addr) != 0) {
                        minit_diag_nodrv(name);
                        return;
                }
        } else {
                minit_diag_nodrv(name);
                return;
        }
        if (read_addr == 0U || write_addr == 0U) {
                minit_diag_nodrv(name);
                return;
        }
        base = minit_install(name);
        d6fs_backing_read_addr = minit_export(name, base, 1U);
        storage_patch_module_jump(base, (kword_t *)(unsigned long)
            minit_export(name, base, 15U), minit_clock_target());
        storage_patch_module_jump(base, (kword_t *)(unsigned long)
            minit_export(name, base, 16U), minit_clock_target());
        storage_patch_module_jump(base, (kword_t *)(unsigned long)
            minit_export(name, base, 17U), minit_clock_target());
        storage_patch_module_jump(base, (kword_t *)(unsigned long)
            minit_export(name, base, 18U), minit_clock_target());
        d6fs_backing_write_addr = minit_export(name, base, 2U);
        callback_read = minit_export(name, base, 3U);
        callback_write = minit_export(name, base, 4U);
        if (members == 1U && blockset_read_addr == 0U) {
                unsigned int direct_read;
                unsigned int direct_write;

                direct_read = minit_export(name, base, 5U);
                direct_write = minit_export(name, base, 6U);
                backing_ops = ((kword_t)direct_read << 18U) |
                    (kword_t)direct_write;
        } else {
                backing_ops = ((kword_t)d6fs_backing_read_addr << 18U) |
                    (kword_t)d6fs_backing_write_addr;
                storage_patch_module_jump(base,
                    (kword_t *)(unsigned long)callback_read, read_addr);
                storage_patch_module_jump(base,
                    (kword_t *)(unsigned long)callback_write, write_addr);
        }
        /* Secondary direct D6FS mounts need the physical DSK bindings even
         * when the boot root uses a multi-member BLOCKSET. The D6FS adapter
         * passes (unit, sector, buffer); the relocated DSK MRES entry takes
         * (encoded controller address, buffer) instead. Patch through the
         * fixed dsk270_read_sector/dsk270_write_sector ABI converters, not
         * directly to the MRES addresses. Patch both the ordinary branch
         * and root-accounting PUSHJ sites during KINIT. */
        read_addr = module_service_get(MODULE_SERVICE_DSK_READ_SECTOR);
        write_addr = module_service_get(MODULE_SERVICE_DSK_WRITE_SECTOR);
        if (read_addr != 0U) {
                storage_patch_module_jump(base, (kword_t *)(unsigned long)
                    minit_export(name, base, 7U),
                    (unsigned int)(unsigned long)&dsk270_read_sector);
                storage_patch_module_jump(base, (kword_t *)(unsigned long)
                    minit_export(name, base, 11U),
                    (unsigned int)(unsigned long)&dsk270_read_sector);
        }
        if (write_addr != 0U) {
                storage_patch_module_jump(base, (kword_t *)(unsigned long)
                    minit_export(name, base, 8U),
                    (unsigned int)(unsigned long)&dsk270_write_sector);
                storage_patch_module_jump(base, (kword_t *)(unsigned long)
                    minit_export(name, base, 12U),
                    (unsigned int)(unsigned long)&dsk270_write_sector);
        }
        /* The per-mount direct adapter is also used by secondary D6FS
         * instances.  Patch DRM independently of the root backing so a
         * multi-DSK root does not disable later direct or interleaved DRM
         * mounts.  Unpatched slots fail safely in the MRES. */
        read_addr = module_service_get(MODULE_SERVICE_DRM_READ_BLOCK);
        write_addr = module_service_get(MODULE_SERVICE_DRM_WRITE_BLOCK);
        if (read_addr != 0U)
                {
                        storage_patch_module_jump(base,
                            (kword_t *)(unsigned long)
                            minit_export(name, base, 9U),
                            (unsigned int)(unsigned long)&drm236_read_block);
                        storage_patch_module_jump(base,
                            (kword_t *)(unsigned long)
                            minit_export(name, base, 13U),
                            (unsigned int)(unsigned long)&drm236_read_block);
                }
        if (write_addr != 0U)
                {
                        storage_patch_module_jump(base,
                            (kword_t *)(unsigned long)
                            minit_export(name, base, 10U),
                            (unsigned int)(unsigned long)&drm236_write_block);
                        storage_patch_module_jump(base,
                            (kword_t *)(unsigned long)
                            minit_export(name, base, 14U),
                            (unsigned int)(unsigned long)&drm236_write_block);
                }
        if (d6fs_reader_bootstrap_call(backing_ops) != 0) {
                minit_diag_notok(name);
                return;
        }
        {
                unsigned int service;

                service = minit_export(name, base, 0U);
                extern kword_t sys_d6fs_rawread_jump;
                extern kword_t sys_d6fs_mount_jump;

                storage_patch_jump(&fs_d6fs_service_jump, service);
                minit_bind(name, base, 19U,
                    &sys_d6fs_rawread_jump);
                minit_bind(name, base, 20U,
                    &sys_d6fs_mount_jump);
                mfsdev_present_mark(MONITORFS_DEV_D6SET0);
        }
        minit_diag_loaded(name);
}
#endif

/** Install a pinned MonitorFS MRES before any runtime MM allocations. */
void
mfsdev_install_minit(void)
{
        extern kword_t mfsdev_lookup_entry;
        extern kword_t mfsdev_readdir_entry;
        extern kword_t mfsdev_stat_entry;
        extern kword_t mfsdev_readchar_entry;
        extern kword_t mfsproc_lookup_entry;
        extern kword_t mfsproc_readdir_entry;
        extern kword_t mfsproc_stat_entry;
        extern kword_t mfsproc_read_words_entry;
        extern kword_t mfs_parent_entry;
        extern kword_t mfs_parent_name_entry;
        extern kword_t mfs_lookup_overlay_entry;
        extern kword_t mfs_readdir_overlay_entry;
        extern kword_t mfs_teardown_entry;
        extern kword_t mfs_procinfo_entry;
        static kword_t *const slots[] = {
                &mfsdev_lookup_entry,
                &mfsdev_readdir_entry,
                &mfsdev_stat_entry,
                &mfsdev_readchar_entry,
                &mfsproc_lookup_entry,
                &mfsproc_readdir_entry,
                &mfsproc_stat_entry,
                &mfsproc_read_words_entry,
                &mfs_parent_entry,
                &mfs_parent_name_entry,
                &mfs_lookup_overlay_entry,
                &mfs_readdir_overlay_entry,
                &mfs_teardown_entry,
                &mfs_procinfo_entry,
        };
        unsigned int base;
        unsigned int i;
        kword_t name;

        name = (kword_t)SIXBIT("MFS   ");
        base = minit_install(name);
        for (i = 0U; i < sizeof(slots) / sizeof(slots[0]); ++i)
                minit_bind(name, base, i, slots[i]);
}

/** @brief Register MonitorFS device namespace after module services are known. */
void
mfsdev_minit(void)
{
        /* The index is the public MONITORFS_DEV_* value. Only boot-time
         * storage is used; absent entries are left untouched as before. */
        static const kword_t names[MONITORFS_DEV_COUNT] = {
                PDP10_SIX6('C','T','Y','0',' ',' '), /* MONITORFS_DEV_CTY0 */
                PDP10_SIX6('C','L','K','0',' ',' '), /* MONITORFS_DEV_CLK0 */
                PDP10_SIX6('P','T','R','0',' ',' '), /* MONITORFS_DEV_PTR0 */
                PDP10_SIX6('P','T','P','0',' ',' '), /* MONITORFS_DEV_PTP0 */
                PDP10_SIX6('C','R','0',' ',' ',' '), /* MONITORFS_DEV_CR0 */
                PDP10_SIX6('C','P','0',' ',' ',' '), /* MONITORFS_DEV_CP0 */
                PDP10_SIX6('D','C','S','0',' ',' '), /* MONITORFS_DEV_DCS0 */
                PDP10_SIX6('G','E','0',' ',' ',' '), /* MONITORFS_DEV_GE0 */
                PDP10_SIX6('D','P','Y','0',' ',' '), /* MONITORFS_DEV_DPY0 */
                PDP10_SIX6('T','T','Y','0',' ',' '), /* MONITORFS_DEV_TTY0 */
                PDP10_SIX6('W','C','N','S','L','S'), /* MONITORFS_DEV_WCNSLS */
                PDP10_SIX6('O','C','N','S','L','S'), /* MONITORFS_DEV_OCNSLS */
                PDP10_SIX6('D','T','C','0',' ',' '), /* MONITORFS_DEV_DTC0 */
                PDP10_SIX6('M','T','C','0',' ',' '), /* MONITORFS_DEV_MTC0 */
                PDP10_SIX6('D','S','K','0',' ',' '), /* MONITORFS_DEV_DSK0 */
                PDP10_SIX6('S','L','V','0',' ',' '), /* MONITORFS_DEV_SLV0 */
                PDP10_SIX6('D','6','S','E','T','0'), /* MONITORFS_DEV_D6SET0 */
                PDP10_SIX6('D','R','M','0',' ',' '), /* MONITORFS_DEV_DRM0 */
                PDP10_SIX6('L','P','T','0',' ',' '), /* MONITORFS_DEV_LPT0 */
                PDP10_SIX6('T','T','Y','D','P','Y'), /* MONITORFS_DEV_TTYDPY0 */
        };
        kword_t present;
        unsigned int i;

        present = mfsdev_present;
        for (i = 0U; i < MONITORFS_DEV_COUNT; ++i) {
                if ((present & 1UL) != 0UL)
                        mfsdev_names[i] = names[i];
                present >>= 1;
        }
}

#if KINIT_FULL
/** @brief Probe/install SLV and publish its interrupt handler service. */
void
slv_minit(void)
{
        kword_t st;
        kword_t name;
        unsigned int level;

        name = (kword_t)SIXBIT("SLV   ");
        minit_slv_cono(SLV_PROBE_PI);
        st = minit_slv_coni();
        if ((st & SLV_PI_MASK) != SLV_PROBE_PI) {
                minit_slv_cono(0);
                minit_diag_nodev(name);
                return;
        }
        /* DPY owns PI7 as a hardware BLKO data channel.  Keep SLV low
         * priority by sharing ordinary PI6 dispatch with CLK in that case. */
        level = dpy_pi7_reserved != 0U ? SLV_DPY_ALT_PI_LEVEL :
            SLV_NATIVE_PI_LEVEL;
        {
                unsigned int base;
                unsigned int handler;

                base = minit_install(name);
                handler = minit_export(name, base, 0U);
                storage_patch_jump((kword_t *)(unsigned long)handler,
                    SLV_CO_CLEAR_IRQ | level);
                minit_slv_cono(SLV_CO_CLEAR_IRQ | level);
                minit_register(name, level, handler, 0U);
                mfsdev_present_mark(MONITORFS_DEV_SLV0);
        }
        minit_diag_ok(name);
}
#endif
