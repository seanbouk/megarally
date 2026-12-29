/* Sub CPU: the best times and medals, kept in the Mega CD's backup RAM. Included by sub.c.
   Saved as soon as a race is finished, so it's safe to switch off then. We never format the backup RAM: that
   would wipe other games' saves. The BIOS does the work: bram() in sub_crt.s calls it. */
s32 bram(u16 what, const void *a0, const void *a1);              /* -1 if it failed; bram_d1 is what it left in d1 */
extern u16 bram_d1;
enum { BR_INIT, BR_STAT, BR_SEARCH, BR_READ, BR_WRITE, BR_DELETE, BR_FORMAT, BR_DIR, BR_VERIFY };

#define SAVE_BLOCKS (sizeof(Saved) / 64)
static const struct { char name[11]; u8 mode; u16 blocks; } save_file = { "MEGARALLY__", 0, SAVE_BLOCKS };
static Saved saved;
static u16 br_work[0x640 / 2], br_text[6];       /* the BIOS's, for as long as we run */
static u16 driving;            /* course << 4 | car */
static u16 kept, helped;       /* this race: its result has been dealt with; the autopilot has driven some of it */

static u16 save_sum(void) {
    const u16 *p = (const u16 *)&saved.best; u16 t = 0x5A5A;
    for (u16 i = 0; i < sizeof saved.best / 2; i++) t = (u16)(t << 1 | t >> 15) + p[i];
    return t;
}

static void blank(void) {
    u16 *p = (u16 *)&saved;
    for (u16 i = 0; i < sizeof saved / 2; i++) p[i] = 0;
    saved.magic = SAVE_MAGIC; saved.version = SAVE_VERSION;
}

static void load_bests(void) {
    blank();
    if (bram(BR_INIT, br_work, br_text) < 0) { saved.state = bram_d1 ? SAVE_UNREADY : SAVE_NONE; return; }
    s32 size = bram(BR_SEARCH, save_file.name, 0);
    if (size < 0) {
        if (bram(BR_STAT, 0, br_text) < (s32)SAVE_BLOCKS) saved.state = SAVE_FULL;
        return;
    }
    if (size != SAVE_BLOCKS) return;                             /* another version's: written over when there's something to save */
    if (bram(BR_READ, save_file.name, &saved) < 0 || saved.magic != SAVE_MAGIC || saved.version != SAVE_VERSION || saved.sum != save_sum()) blank();
    saved.state = SAVE_OK;
}

static void write_bests(void) {
    if (saved.state == SAVE_NONE || saved.state == SAVE_UNREADY) return;
    saved.state = SAVE_OK;
    saved.sum = save_sum();
    if (bram(BR_WRITE, &save_file, &saved) < 0 || bram(BR_VERIFY, &save_file, &saved) < 0) saved.state = SAVE_FULL;
}

/* a race is over: 1 if it was the best time yet */
static u16 keep_result(u16 time, u16 fastest, u16 place) {
    Best *b = &saved.best[driving & 15][driving >> 4 & 15];
    u16 record = !b->race || time < b->race, better = record;
    if (record) b->race = time;
    if (fastest && (!b->lap || fastest < b->lap)) { b->lap = fastest; better = 1; }
    if (place && place < 4 && (!b->medal || place < b->medal)) { b->medal = place; better = 1; }
    if (better) write_bests();
    return record;
}
