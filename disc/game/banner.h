/* Sub CPU: the banner over the start line. Included by sub.c. One player only.
   The board is one flat picture (art/banner.png), always drawn square on, so the graphics chip only has to scale it: it
   goes into its own 320x24 buffer, tiles running down each column. It is redrawn when its size changes, or every second frame in
   a tilted view, where the main CPU has little time to copy pictures. Its posts are plain sprites, which the main CPU makes. */
#define BANNER_BUF  0x7000     /* from the start of Word RAM, 4KB */
#define BOARD_LOW   819        /* its bottom and top above the road, 1/128 m: 6.4m and 7.2m. We look from 6m, so it leaves over the top of the screen */
#define BOARD_HIGH  922
#define BOARD_FAR   30         /* pieces of the course it can be seen from */
#define POST_OUT    768        /* each post from the middle of the road, 1/128 m; the board reaches both */

typedef struct { s16 w, h, cut; } Board;
static Board board;                          /* on screen: pixels wide and high, and how much of it is above the view */
static u16 board_ticks = 20, new_big, word;                            /* new_big: big letters to copy this frame; word: START, LAP 2, LAP 3 or FINISH, from the top of its picture */

/* Something 'ahead' of us along the road (1/128 m) with its foot at height h: how many pixels of it are behind a crest, from the bottom.
   Finds the piece between us that comes highest up the screen. By distance along the road, which is near enough. Every other piece will do. */
static s16 hidden(s16 ahead, s16 h) {
    if (ahead <= 1024) return 0;
    s16 far = CAM_BACK * 128 + ahead, e = eye - h, top_e = e, top_z = far, zk = CAM_BACK * 128 - along;
    u16 j = seg;
    for (; zk < far - 256; zk += 1024) {
        s16 ek = eye - height[j];
        if (zk > 1024 && muls(ek, top_z) < muls(top_e, zk)) { top_e = ek; top_z = zk; }
        j += 2; if (j >= co->n) j -= co->n;
    }
    return top_z == far ? 0 : divs((s32)e << 8, far) - divs((s32)top_e << 8, top_z);
}

static __attribute__((noinline)) void place_banner(void) {
    u16 had = inf.banner.cols, was_fresh = inf.banner.fresh;
    inf.banner.fresh = 0;
#ifdef NO_BANNER
    return;
#endif
    inf.banner.cols = 0; inf.banner.post[0].wide = inf.banner.post[1].wide = 0;
    if (split_on) return;
    s16 away = LINE - seg;
    if (away < -4) away += co->n;
    if (away > BOARD_FAR) return;
    if (!had) word = !rounds && seg < 8 ? 0 : lap == LAPS ? 3 : lap;       /* it doesn't change while we can see it */
    const Seg *s = &co->seg[LINE];
    s16 ground_at = height[LINE], dx = s->x - cam_x, dz = s->z - cam_z;
    s16 x = (muls(dx, view_c) - muls(dz, view_s)) >> 14, z = (muls(dx, view_s) + muls(dz, view_c)) >> 14;
    s16 c = cs(s->head - yaw), d = sn(s->head - yaw), hid = hidden((away << 9) - along, ground_at);

    for (u16 i = 0; i < 2; i++) {
        s16 out = i ? POST_OUT : -POST_OUT, pz_ = z - (muls(out, d) >> 14);
        if (pz_ < 1100) continue;                                /* 8.6m: off the sides by then */
        s16 sc = divu((u32)FOCAL * 128 * 256, pz_);
        s32 at = muls(x + (muls(out, c) >> 14), sc) >> 15;
        if (at < -168 || at > 168) continue;
        s16 lean_by = muls(inf.tilt_now, at) >> 8;
        s16 top = ((hor + (s16)(muls(eye - ground_at - BOARD_HIGH, sc) >> 11)) >> 4) + lean_by, foot = ((hor + (s16)(muls(eye - ground_at, sc) >> 11)) >> 4) + lean_by - hid;
        if (top < VIEW_TOP) top = VIEW_TOP;
        if (foot > VIEW_END) foot = VIEW_END;
        if (foot - top < 2) continue;
        inf.banner.post[i].x = 160 + at - 4; inf.banner.post[i].top = top; inf.banner.post[i].foot = foot;
        inf.banner.post[i].wide = sc > 3000 ? 3 : sc > 1300 ? 2 : 1;
    }

    if (z < 700) return;
    s16 sc = divu((u32)FOCAL * 128 * 256, z);
    s16 top = (hor + (s16)(muls(eye - ground_at - BOARD_HIGH, sc) >> 11)) >> 4, low = (hor + (s16)(muls(eye - ground_at - BOARD_LOW, sc) >> 11)) >> 4;
    inf.mist[1] = mist(sc);
    s16 foot = (hor + (s16)(muls(eye - ground_at, sc) >> 11)) >> 4;
    if (low <= VIEW_TOP || foot - hid <= low) return;
    s16 w = muls(size(c), (s16)(muls(sc, 12) >> 8)) >> 14;          /* narrower when we're turned from it */
    if (w < 12) return;
    if (w > BANNER_WIDE) w = BANNER_WIDE;                        /* all there's room for in video memory. It's nearly gone by then */
    s16 at = 160 + (muls(x, sc) >> 15);
    if (at < -(w >> 1) || at > 320 + (w >> 1)) return;
    Board now = { w, low - top, top < VIEW_TOP ? VIEW_TOP - top : 0 };
    if (now.h < 1) now.h = 1;
    if (now.h - now.cut > 24) now.cut = now.h - 24;
    u16 tilted = bank_now && tilt_set();                         /* the main CPU has little time then: every second frame, and not when it's nearly gone */
    if (!had || ((now.w != board.w || now.h != board.h || now.cut != board.cut) && !spinning && !new_big && !(tilted && (was_fresh || w > 200)))) { board = now; inf.banner.fresh = 1; }
    inf.banner.x = at - (board.w >> 1); inf.banner.y = low - board.h + board.cut; inf.banner.cols = (board.w + 7) >> 3;       /* perhaps still last frame's picture */
    if (inf.banner.y < VIEW_TOP) inf.banner.y = VIEW_TOP;
}

static void draw_banner(void) {
    u16 t = STOPWATCH, n = board.h - board.cut, kb = (inf.banner.cols * 96 + 1023) >> 10;
    clear_buf((u8 *)WR + BANNER_BUF + kb * 1024, kb);
    s16 across = divu((u32)BANNER_W << 11, board.w);             /* texels a pixel, 1/2048 */
    u16 rows = divu(16UL << 11, board.h);
    s32 down = (s32)rows << 8;
    s32 p[8];
    p[0] = (32L << 19) + ((s32)across << 7);
    p[1] = ((s32)(32 + word * 16) << 19) + (down >> 1) + (mulu(rows, board.cut) << 8);
    p[2] = (s32)across << 16; p[3] = 0; p[4] = down;
    trace_lines(trace_at, p, n);
    Job *j = job_end;
    j->map = banner_map; j->cells = 2; j->start = BANNER_BUF >> 2; j->off = 0; j->w = board.w; j->h = n;
    j->trace = (u32)(trace_at - (u8 *)WR) >> 2;
    trace_at += n * 8;
    if (!njobs++) chip_t0 = STOPWATCH;
    job_end = j + 1;
    chip_kick();
    board_ticks = (STOPWATCH - t) & 0xFFF;
}
