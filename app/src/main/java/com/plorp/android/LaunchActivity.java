package com.plorp.android;

import android.app.Activity;
import android.content.Intent;
import android.os.Bundle;

/** The app icon. As the default home app MainActivity lives in Android's home
 *  task, and a plain start would make a second one beside it: ask for home then. */
public class LaunchActivity extends Activity {
    @Override protected void onCreate(Bundle b) {
        super.onCreate(b);
        Intent i = Bridge.isHome(this)
                ? new Intent(Intent.ACTION_MAIN).addCategory(Intent.CATEGORY_HOME)
                : new Intent(this, MainActivity.class);
        startActivity(i.addFlags(Intent.FLAG_ACTIVITY_NEW_TASK));
        finish();
    }
}
