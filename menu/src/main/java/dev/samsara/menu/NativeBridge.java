package dev.samsara.menu;
import android.content.res.AssetManager;
import java.io.File;
/** Renderer calls only after the module thread has loaded the library. */
final class NativeBridge {
    private static boolean loaded;
    static synchronized void ensureLoaded() { ensureLoaded(null); }
    static synchronized void ensureLoaded(String directory) {
        if (loaded) return;
        File library = directory == null ? null : new File(directory, "libsamsara_ui.so");
        if (library != null && library.isFile()) System.load(library.getAbsolutePath());
        else System.loadLibrary("samsara_ui");
        loaded = true;
    }
    static native boolean create(AssetManager assets, String files);
    static native int frame(int width, int height, int bufferWidth, int bufferHeight, float dt, float density);
    static native void cancelInput();
    static native void pointer(int action, float x, float y, float amount);
    static native void command(int command);
    static native void search(String value);
    static native float[] quickRegions();
    static native float[] titleRegions();
    static native void quickTouch(int action, float x, float y, float dx, float dy);
    static native void musicFeed(String[] text,int[] values,float highlight,byte[] cover,String[] tracks);
    static native int[] musicCommands();
    static native String musicQuery();
    static native int[] gameAccounts(String status);
    static native boolean layoutPickerRequested();
    static native void layoutSelection(String path,String error);
    private NativeBridge() {}
}


