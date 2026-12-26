package com.plorp.android;

import android.view.Surface;

interface IVideo {
    int pid();
    /** null: returns when nothing draws to the old one any more. */
    void surface(in Surface surface, int w, int h);
    /** Plays the session file; returns when the player has ended, with its exit status. app dies: it leaves too. */
    int run(String session, IBinder app);
    /** Not to be seen for now: paused, nothing drawn. */
    oneway void hold(boolean on);
    /** Writes its place and ends. */
    oneway void stop();
}
