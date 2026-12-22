package de.dreambox.rcu;

public final class BleBridge {
    static {
        System.loadLibrary("dreamble");
    }
    public static native String nativeQueryDevices(boolean doScan);
    public static native int nativeConnect(String mac, boolean connect);
    public static native int nativeVibrate(String mac);
    public static native int nativeSetLed(String mac, boolean irMode, int r, int g, int b);

    public static native int nativeAudioOpen();
    public static native int nativeAudioRead48kStereo(byte[] outPcm);
    public static native int nativeAudioRead16kMono(byte[] outPcm);
    public static native void nativeAudioClose();
}
