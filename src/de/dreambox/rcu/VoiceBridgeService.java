package de.dreambox.rcu;

import android.app.Service;
import android.content.BroadcastReceiver;
import android.content.Context;
import android.content.Intent;
import android.os.IBinder;

public class VoiceBridgeService extends Service {
    public static class BootReceiver extends BroadcastReceiver {
        @Override
        public void onReceive(Context context, Intent intent) {
            try {
                context.startService(new Intent(context, VoiceBridgeService.class));
            } catch (Throwable ignored) {}
        }
    }

    @Override
    public void onCreate() {
        super.onCreate();
        try {
            Intent srv = new Intent();
            srv.setClassName("com.google.android.tv.remote.service", "com.google.android.tv.remote.service.RemoteService");
            startService(srv);
        } catch (Throwable ignored) {}
    }

    @Override
    public int onStartCommand(Intent intent, int flags, int startId) {
        return START_STICKY;
    }

    @Override
    public IBinder onBind(Intent intent) {
        return null;
    }
}
