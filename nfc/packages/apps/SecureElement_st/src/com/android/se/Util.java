package com.android.se;

public class Util {
    private static final String TAG = "Util";

    public static final byte END = -1;

    public static byte[] copy(byte[] src) {
        if (src == null) {
            return new byte[0];
        }
        byte[] dest = new byte[src.length];
        System.arraycopy(src, 0, dest, 0, src.length);
        return dest;
    }
}
