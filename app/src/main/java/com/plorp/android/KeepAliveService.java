package com.plorp.android;

import android.app.Service;
import android.content.Intent;
import android.os.Binder;
import android.os.IBinder;

/** Does nothing. While Muse plays, MuseService binds to it, so that Android keeps
 *  the launcher's process running in the background: it feeds Muse the next track. */
public class KeepAliveService extends Service {
    @Override public IBinder onBind(Intent i) { return new Binder(); }
}
