package com.plorp.android;

import android.media.MediaCodecInfo;
import android.media.MediaCodecInfo.CodecProfileLevel;
import android.media.MediaCodecInfo.VideoCapabilities;
import android.media.MediaCodecList;
import android.util.Log;

import java.util.Arrays;

/** What the device's own video decoders take: pd_bridge.h's pd_video_caps, three numbers a codec. */
final class VideoCaps {
    private static int[] caps;

    static synchronized int get(int i) {
        if (caps == null) {
            caps = new int[9];
            ask("video/avc", 0, 0);
            ask("video/hevc", CodecProfileLevel.HEVCProfileMain, 3);
            ask("video/hevc", CodecProfileLevel.HEVCProfileMain10, 6);
            Log.i("plorp", "video decoders (lines, lines at 60, kbit/s; H.264, HEVC, HEVC 10): " + Arrays.toString(caps));
        }
        return i < caps.length ? caps[i] : 0;
    }

    private static void ask(String type, int profile, int at) {
        for (MediaCodecInfo c : new MediaCodecList(MediaCodecList.REGULAR_CODECS).getCodecInfos()) {
            if (c.isEncoder() || !c.isHardwareAccelerated() || !Arrays.asList(c.getSupportedTypes()).contains(type)) continue;
            MediaCodecInfo.CodecCapabilities k = c.getCapabilitiesForType(type);
            VideoCapabilities v = k.getVideoCapabilities();
            if (v == null || k.isFeatureRequired(MediaCodecInfo.CodecCapabilities.FEATURE_SecurePlayback)) continue;
            boolean has = profile == 0;
            for (CodecProfileLevel p : k.profileLevels) has |= p.profile == profile;
            if (!has) continue;
            caps[at] = Math.max(caps[at], tallest(v, 30));
            caps[at + 1] = Math.max(caps[at + 1], tallest(v, 60));
            caps[at + 2] = Math.max(caps[at + 2], v.getBitrateRange().getUpper() / 1000);
        }
    }

    private static int tallest(VideoCapabilities v, int fps) {
        for (int h : new int[] {2160, 1440, 1080, 720, 480})
            if (v.areSizeAndRateSupported(h == 480 ? 848 : h * 16 / 9, h, fps)
                    || h == 1080 && v.areSizeAndRateSupported(1920, 1088, fps)) return h;      // in steps of 16 lines
        return 0;
    }

    private VideoCaps() {}
}
