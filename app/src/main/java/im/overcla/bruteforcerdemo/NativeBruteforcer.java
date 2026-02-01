package im.overcla.bruteforcerdemo;

public class NativeBruteforcer {
    static {
        System.loadLibrary("bruteforce-native");
    }

    public interface BruteforceCallback {
        void onProgress(long current, long total, long rate);

        void onFound(String result);
    }

    public native String testNative();

    //
    // jlong startRange,
    //        jlong endRange,
    //        jstring target,
    public native void startBruteforce(long startRange, long endRange, String target, BruteforceCallback callback);

    public native void setThermalThrottle(boolean shouldThrottle);

    public native void stop();
}
