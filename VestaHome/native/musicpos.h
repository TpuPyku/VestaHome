// musicpos.h - the music's place in its track kept over a restart (the user 2026-12-06: "the pause's place is lost
// after a restart - it matters on long tracks, an audiobook"). The place (whole seconds) goes to the ini as
// music.pos: the power goes without a word, so it is written while it changes - paused at once, playing only a long
// track and once a minute (the flash). Plain functions, tested by test_musicpos.
#ifndef MUSICPOS_H
#define MUSICPOS_H

enum { kMusicPosLong = 300,   // a track this long (s) or longer has its place written while it plays
       kMusicPosStep = 60,    // ... every minute it goes
       kMusicPosEnd = 5 };    // the last seconds: not a place to come back to

// The place to write now: pos the track's place, saved the one written, len its length (s; 0 not known).
static bool MusicPosSave(bool playing, int pos, int saved, int len)
{
    int moved = pos > saved ? pos - saved : saved - pos;
    if (!playing)
        return moved >= 2;
    return len >= kMusicPosLong && moved >= kMusicPosStep;
}

// Where the remembered track starts: its place, or the start (none, not known, or its very end).
static int MusicPosStart(int pos, int len)
{
    return pos > 0 && pos < len - kMusicPosEnd ? pos : 0;
}

#endif
