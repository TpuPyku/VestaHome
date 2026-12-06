// playorder.h - the music's order: the repeat modes and the shuffle (the user 2026-12-04: one button for "the track /
// the folder / everything", the shuffle played the same tracks again - rand() of the whole folder each time).
#pragma once

// music.repeat in the ini: 0 off, 1 the folder (the old "repeat on" went round the playlist), 2 the track, 3 everything
enum { RPT_OFF = 0, RPT_FOLDER = 1, RPT_ONE = 2, RPT_ALL = 3 };

// The button's next mode: off -> the track -> the folder -> everything -> off (the user's order).
int RepeatNext(int mode);

// What the step (dir +1 / -1) from place pos of n leads to: a place 0..n-1, or one of these.
enum { STEP_STOP = -1, STEP_NEXT_DIR = -2, STEP_PREV_DIR = -3 };
// automatic: the track ended by itself (the track's repeat plays it again; off stops past the end); by hand the list
// goes round, everything goes on to the next / previous folder.
int PlayStepOf(int pos, int n, int dir, bool automatic, int mode);

// The playing order of n tracks into order[n]: shuffled (each once until all played, `first` first - the one playing)
// or as they are (shuffle false). seed: any number (the tick).
void PlayOrderMake(int* order, int n, int first, bool shuffle, unsigned seed);

// The place of track i in order (-1 none).
int PlayOrderFind(const int* order, int n, int i);
