#include <jni.h>
#include <stdio.h>
#include <stdlib.h>
#include <stdint.h>
#include <string.h>
#include <unistd.h>
#include <fcntl.h>
#include <poll.h>
#include <dirent.h>
#include <errno.h>

static int is_dream_mac_le(const uint8_t le[6]) {
    return (le[5] == 0x00 && le[4] == 0x09 && le[3] == 0x34);
}

static int parse_mac_le(const char *s, uint8_t le[6]) {
    unsigned int m[6];
    if (!s || strlen(s) != 17) return -1;
    if (sscanf(s, "%02x:%02x:%02x:%02x:%02x:%02x",
               &m[0], &m[1], &m[2], &m[3], &m[4], &m[5]) != 6)
        return -1;
    for (int i = 0; i < 6; i++) le[5 - i] = (uint8_t)m[i];
    return is_dream_mac_le(le) ? 0 : -1;
}

static void format_mac_le(const uint8_t le[6], char out[18]) {
    snprintf(out, 18, "%02X:%02X:%02X:%02X:%02X:%02X",
             le[5], le[4], le[3], le[2], le[1], le[0]);
}

static int has_active_btrcu_input(void) {
    DIR *d = opendir("/sys/class/input");
    if (!d) return 0;
    struct dirent *de;
    int found = 0;
    while ((de = readdir(d)) != NULL) {
        if (strncmp(de->d_name, "input", 5) != 0) continue;
        char path[128], name[128] = {0};
        snprintf(path, sizeof(path), "/sys/class/input/%s/name", de->d_name);
        FILE *f = fopen(path, "r");
        if (f) {
            if (fgets(name, sizeof(name), f) && strstr(name, "bluetooth le")) {
                found = 1;
            }
            fclose(f);
        }
        if (found) break;
    }
    closedir(d);
    return found;
}

static void drain_fd(int fd, int wait_ms) {
    struct pollfd pfd = { .fd = fd, .events = POLLIN };
    uint8_t buf[512];
    int loops = (wait_ms > 0) ? (wait_ms / 250) : 1;
    if (loops < 1) loops = 1;
    for (int i = 0; i < loops; i++) {
        int ret = poll(&pfd, 1, wait_ms > 0 ? 250 : 0);
        if (ret > 0 && (pfd.revents & POLLIN)) {
            while (read(fd, buf, sizeof(buf)) > 0) {}
        }
    }
}

static size_t parse_packet(const uint8_t *buf, ssize_t n, char *out, size_t pos, size_t max_out) {
    if (n >= 13 && is_dream_mac_le(&buf[6]) && pos + 64 < max_out) {
        char mac[18];
        format_mac_le(&buf[6], mac);
        pos += snprintf(out + pos, max_out - pos, "DEV|%s|CONN=%d\n", mac, (buf[12] == 0x6d) ? 1 : 0);
        return pos;
    }
    if (n >= 8 && is_dream_mac_le(&buf[0]) && pos + 128 < max_out) {
        char mac[18];
        format_mac_le(&buf[0], mac);
        if (n >= 10 && buf[7] >= 0x20 && buf[7] < 0x7f) {
            char name[64] = {0};
            size_t nlen = (size_t)(n - 7);
            if (nlen >= sizeof(name)) nlen = sizeof(name) - 1;
            memcpy(name, &buf[7], nlen);
            pos += snprintf(out + pos, max_out - pos, "DEV|%s|CONN=0\n", mac);
            pos += snprintf(out + pos, max_out - pos, "RSSI|%s|%d\n", mac, (int8_t)buf[6]);
            pos += snprintf(out + pos, max_out - pos, "NAME|%s|%s\n", mac, name);
        } else if (n == 8) {
            int conn = (buf[6] == 0x01) ? 1 : 0;
            pos += snprintf(out + pos, max_out - pos, "DEV|%s|CONN=%d\n", mac, conn);
            if (buf[7] > 0 && buf[7] <= 100) {
                pos += snprintf(out + pos, max_out - pos, "BAT|%s|%d\n", mac, buf[7]);
            }
        }
    }
    return pos;
}

JNIEXPORT jstring JNICALL
Java_de_dreambox_rcu_BleBridge_nativeQueryDevices(JNIEnv *env, jclass cls, jboolean doScan) {
    int fd = open("/dev/ble", O_RDWR | O_NONBLOCK);
    if (fd < 0) return (*env)->NewStringUTF(env, "");

    drain_fd(fd, 0);
    uint8_t init_cmd[1] = { 0x62 };
    (void)write(fd, init_cmd, 1);

    char out[4096];
    size_t pos = 0;
    out[0] = '\0';

    struct pollfd pfd = { .fd = fd, .events = POLLIN };
    uint8_t buf[512];

    if (doScan) {
        drain_fd(fd, 250);
        uint8_t scan_on[2]  = { 0x66, 0x01 };
        uint8_t scan_off[1] = { 0x67 };
        (void)write(fd, scan_on, 2);

        for (int i = 0; i < 20; i++) {
            if (poll(&pfd, 1, 250) > 0 && (pfd.revents & POLLIN)) {
                ssize_t n;
                while ((n = read(fd, buf, sizeof(buf))) > 0) {
                    pos = parse_packet(buf, n, out, pos, sizeof(out));
                }
            }
        }
        (void)write(fd, scan_off, 1);
        drain_fd(fd, 250);
    } else {
        for (int i = 0; i < 2; i++) {
            if (poll(&pfd, 1, 250) > 0 && (pfd.revents & POLLIN)) {
                ssize_t n;
                while ((n = read(fd, buf, sizeof(buf))) > 0) {
                    pos = parse_packet(buf, n, out, pos, sizeof(out));
                }
            }
        }
    }



    close(fd);
    return (*env)->NewStringUTF(env, out);
}

JNIEXPORT jint JNICALL
Java_de_dreambox_rcu_BleBridge_nativeConnect(JNIEnv *env, jclass cls, jstring jmac, jboolean connect) {
    const char *s = (*env)->GetStringUTFChars(env, jmac, NULL);
    uint8_t le[6];
    int rc = parse_mac_le(s, le);
    (*env)->ReleaseStringUTFChars(env, jmac, s);
    if (rc < 0) return -1;

    int fd = open("/dev/ble", O_RDWR | O_NONBLOCK);
    if (fd < 0) return -1;
    drain_fd(fd, 0);
    uint8_t init_cmd[1] = { 0x62 };
    (void)write(fd, init_cmd, 1);
    drain_fd(fd, 250);

    ssize_t w1, w2;
    if (connect) {
        uint8_t conn[7] = { 0x64, le[0], le[1], le[2], le[3], le[4], le[5] };
        uint8_t bond[7] = { 0xe6, le[0], le[1], le[2], le[3], le[4], le[5] };
        w1 = write(fd, conn, 7);
        drain_fd(fd, 500);
        w2 = write(fd, bond, 7);
        drain_fd(fd, 1500);
    } else {
        uint8_t disc[7] = { 0x65, le[0], le[1], le[2], le[3], le[4], le[5] };
        w1 = write(fd, disc, 7);
        w2 = 7;
        drain_fd(fd, 400);
    }
    close(fd);
    return (w1 == 7 && w2 == 7) ? 0 : -2;
}

JNIEXPORT jint JNICALL
Java_de_dreambox_rcu_BleBridge_nativeVibrate(JNIEnv *env, jclass cls, jstring jmac) {
    const char *s = (*env)->GetStringUTFChars(env, jmac, NULL);
    uint8_t le[6];
    int rc = parse_mac_le(s, le);
    (*env)->ReleaseStringUTFChars(env, jmac, s);
    if (rc < 0) return -1;

    int fd = open("/dev/ble", O_RDWR | O_NONBLOCK);
    if (fd < 0) return -1;


    uint8_t cmd[8] = { 0xc0, le[0], le[1], le[2], le[3], le[4], le[5], 0x01 };
    ssize_t w = write(fd, cmd, 8);
    drain_fd(fd, 250);
    close(fd);
    return (w == 8) ? 0 : -2;
}

JNIEXPORT jint JNICALL
Java_de_dreambox_rcu_BleBridge_nativeSetLed(JNIEnv *env, jclass cls, jstring jmac, jboolean irMode, jint r, jint g, jint b) {
    const char *s = (*env)->GetStringUTFChars(env, jmac, NULL);
    uint8_t le[6];
    int rc = parse_mac_le(s, le);
    (*env)->ReleaseStringUTFChars(env, jmac, s);
    if (rc < 0) return -1;

    int fd = open("/dev/ble", O_RDWR | O_NONBLOCK);
    if (fd < 0) return -1;


    /* Exakt wie eInputDeviceHandlerDreamBLE::setLed: 10 Bytes [0xb0/0xeb, 6B LE-MAC, B, G, R] */
    uint8_t cmd[10] = {
        irMode ? 0xeb : 0xb0,
        le[0], le[1], le[2], le[3], le[4], le[5],
        (uint8_t)(b & 0xff), (uint8_t)(g & 0xff), (uint8_t)(r & 0xff)
    };
    ssize_t w = write(fd, cmd, 10);
    drain_fd(fd, 500);
    close(fd);
    return (w == 10) ? 0 : -2;
}

#include <sys/ioctl.h>
#include <linux/types.h>
#include <sound/asound.h>

static const int ima_index_table[16] = {
    -1, -1, -1, -1, 2, 4, 6, 8,
    -1, -1, -1, -1, 2, 4, 6, 8
};

static const int ima_step_table[89] = {
    7, 8, 9, 10, 11, 12, 13, 14, 16, 17,
    19, 21, 23, 25, 28, 31, 34, 37, 41, 45,
    50, 55, 60, 66, 73, 80, 88, 97, 107, 118,
    130, 143, 157, 173, 190, 209, 230, 253, 279, 307,
    337, 371, 408, 449, 494, 544, 598, 658, 724, 796,
    876, 963, 1060, 1166, 1282, 1411, 1552, 1707, 1878, 2066,
    2272, 2499, 2749, 3024, 3327, 3660, 4026, 4428, 4871, 5358,
    5894, 6484, 7132, 7845, 8630, 9493, 10442, 11487, 12635, 13899,
    15289, 16818, 18500, 20350, 22385, 24623, 27086, 29794, 32767
};

static inline int16_t decode_ima_nibble(uint8_t nibble, int *predictor, int *step_index) {
    int step = ima_step_table[*step_index];
    int diff = step >> 3;
    if (nibble & 1) diff += step >> 2;
    if (nibble & 2) diff += step >> 1;
    if (nibble & 4) diff += step;
    if (nibble & 8) *predictor -= diff;
    else            *predictor += diff;
    if (*predictor > 32767)  *predictor = 32767;
    if (*predictor < -32768) *predictor = -32768;
    *step_index += ima_index_table[nibble & 0x0f];
    if (*step_index < 0)  *step_index = 0;
    if (*step_index > 88) *step_index = 88;
    return (int16_t)(*predictor);
}

static int g_pcm_fd = -1;
static int g_pred = 0;
static int g_idx = 0;

static void set_mask_bit(struct snd_mask *m, unsigned int bit) {
    m->bits[bit / 32] |= (1U << (bit % 32));
}

static void set_interval_val(struct snd_interval *iv, unsigned int val) {
    iv->min = val;
    iv->max = val;
    iv->openmin = 0;
    iv->openmax = 0;
    iv->integer = 1;
    iv->empty = 0;
}

JNIEXPORT jint JNICALL
Java_de_dreambox_rcu_BleBridge_nativeAudioOpen(JNIEnv *env, jclass cls) {
    if (g_pcm_fd >= 0) {
        close(g_pcm_fd);
        g_pcm_fd = -1;
    }
    int fd = open("/dev/snd/pcmC1D0c", O_RDONLY);
    if (fd < 0) return -errno;

    struct snd_pcm_hw_params hp;
    memset(&hp, 0, sizeof(hp));
    for (int i = 0; i <= SNDRV_PCM_HW_PARAM_LAST_MASK; i++) {
        memset(hp.masks[i].bits, 0xff, sizeof(hp.masks[i].bits));
    }
    for (int i = SNDRV_PCM_HW_PARAM_FIRST_INTERVAL; i <= SNDRV_PCM_HW_PARAM_LAST_INTERVAL; i++) {
        int idx = i - SNDRV_PCM_HW_PARAM_FIRST_INTERVAL;
        hp.intervals[idx].min = 0;
        hp.intervals[idx].max = ~0U;
    }
    hp.rmask = ~0U;

    memset(hp.masks[SNDRV_PCM_HW_PARAM_ACCESS].bits, 0, sizeof(hp.masks[0].bits));
    set_mask_bit(&hp.masks[SNDRV_PCM_HW_PARAM_ACCESS], SNDRV_PCM_ACCESS_RW_INTERLEAVED);

    memset(hp.masks[SNDRV_PCM_HW_PARAM_FORMAT].bits, 0, sizeof(hp.masks[0].bits));
    set_mask_bit(&hp.masks[SNDRV_PCM_HW_PARAM_FORMAT], SNDRV_PCM_FORMAT_IMA_ADPCM);

    set_interval_val(&hp.intervals[SNDRV_PCM_HW_PARAM_CHANNELS - SNDRV_PCM_HW_PARAM_FIRST_INTERVAL], 1);
    set_interval_val(&hp.intervals[SNDRV_PCM_HW_PARAM_RATE - SNDRV_PCM_HW_PARAM_FIRST_INTERVAL], 16000);
    set_interval_val(&hp.intervals[SNDRV_PCM_HW_PARAM_PERIOD_SIZE - SNDRV_PCM_HW_PARAM_FIRST_INTERVAL], 256);
    set_interval_val(&hp.intervals[SNDRV_PCM_HW_PARAM_PERIODS - SNDRV_PCM_HW_PARAM_FIRST_INTERVAL], 8);

    if (ioctl(fd, SNDRV_PCM_IOCTL_HW_PARAMS, &hp) < 0) {
        int e = -errno;
        close(fd);
        return e;
    }

    struct snd_pcm_sw_params sp;
    memset(&sp, 0, sizeof(sp));
    sp.tstamp_mode = SNDRV_PCM_TSTAMP_NONE;
    sp.period_step = 1;
    sp.avail_min = 64;
    sp.start_threshold = 1;
    sp.stop_threshold = 2048;
    sp.silence_threshold = 0;
    sp.silence_size = 0;
    sp.boundary = 2048UL << 16;
    if (ioctl(fd, SNDRV_PCM_IOCTL_SW_PARAMS, &sp) < 0) {
        int e = -errno;
        close(fd);
        return e;
    }

    if (ioctl(fd, SNDRV_PCM_IOCTL_PREPARE) < 0) {
        int e = -errno;
        close(fd);
        return e;
    }

    g_pred = 0;
    g_idx = 0;
    g_pcm_fd = fd;
    return 0;
}

JNIEXPORT jint JNICALL
Java_de_dreambox_rcu_BleBridge_nativeAudioRead48kStereo(JNIEnv *env, jclass cls, jbyteArray outPcm) {
    if (g_pcm_fd < 0) return -1;
    uint8_t adpcm[128];
    struct snd_xferi xfer;
    memset(&xfer, 0, sizeof(xfer));
    xfer.buf = adpcm;
    xfer.frames = 32; /* 64 Bytes = 128 Samples @ 16kHz (8ms Chunk) */

    if (ioctl(g_pcm_fd, SNDRV_PCM_IOCTL_READI_FRAMES, &xfer) < 0) {
        if (errno == EPIPE) {
            ioctl(g_pcm_fd, SNDRV_PCM_IOCTL_PREPARE);
            g_pred = 0;
            g_idx  = 0;
            return 0;
        }
        return -errno;
    }

    int bytes = (int)(xfer.result / 2);
    if (bytes <= 0) return 0;

    static int16_t last_s = 0;
    int16_t stereo[256 * 6];
    int out_idx = 0;
    int i = 0;

    /* 0xff-Sync-Bytes am Stream-Start ueberspringen & Decoder sauber auf 0 setzen */
    while (i < bytes && adpcm[i] == 0xff) {
        g_pred = 0;
        g_idx  = 0;
        last_s = 0;
        i++;
    }

    for (; i < bytes; i++) {
        int16_t nibbles[2];
        nibbles[0] = decode_ima_nibble(adpcm[i] & 0x0f, &g_pred, &g_idx);
        nibbles[1] = decode_ima_nibble((adpcm[i] >> 4) & 0x0f, &g_pred, &g_idx);
        for (int n = 0; n < 2; n++) {
            int16_t cur = nibbles[n];
            int16_t p0 = (int16_t)((2 * last_s + cur) / 3);
            int16_t p1 = (int16_t)((last_s + 2 * cur) / 3);
            int16_t p2 = cur;
            stereo[out_idx++] = p0; stereo[out_idx++] = p0;
            stereo[out_idx++] = p1; stereo[out_idx++] = p1;
            stereo[out_idx++] = p2; stereo[out_idx++] = p2;
            last_s = cur;
        }
    }

    int out_bytes = out_idx * 2;
    if (out_bytes > 0) {
        (*env)->SetByteArrayRegion(env, outPcm, 0, out_bytes, (const jbyte *)stereo);
    }
    return out_bytes;
}

JNIEXPORT void JNICALL
Java_de_dreambox_rcu_BleBridge_nativeAudioClose(JNIEnv *env, jclass cls) {
    if (g_pcm_fd >= 0) {
        close(g_pcm_fd);
        g_pcm_fd = -1;
    }
}

JNIEXPORT jint JNICALL
Java_de_dreambox_rcu_BleBridge_nativeAudioRead16kMono(JNIEnv *env, jclass cls, jbyteArray outPcm) {
    if (g_pcm_fd < 0) return -1;
    uint8_t adpcm[128];
    struct snd_xferi xfer;
    memset(&xfer, 0, sizeof(xfer));
    xfer.buf = adpcm;
    xfer.frames = 32; /* 16 Bytes = 32 Samples @ 16kHz (2ms) */

    if (ioctl(g_pcm_fd, SNDRV_PCM_IOCTL_READI_FRAMES, &xfer) < 0) {
        if (errno == EPIPE) {
            ioctl(g_pcm_fd, SNDRV_PCM_IOCTL_PREPARE);
            g_pred = 0;
            g_idx  = 0;
            return 0;
        }
        return -errno;
    }

    int bytes = (int)(xfer.result / 2);
    if (bytes <= 0) return 0;

    int16_t mono[256];
    int out_idx = 0;
    int i = 0;

    while (i < bytes && adpcm[i] == 0xff) {
        g_pred = 0;
        g_idx  = 0;
        i++;
    }

    for (; i < bytes; i++) {
        mono[out_idx++] = decode_ima_nibble(adpcm[i] & 0x0f, &g_pred, &g_idx);
        mono[out_idx++] = decode_ima_nibble((adpcm[i] >> 4) & 0x0f, &g_pred, &g_idx);
    }

    int out_bytes = out_idx * 2;
    if (out_bytes > 0) {
        (*env)->SetByteArrayRegion(env, outPcm, 0, out_bytes, (const jbyte *)mono);
    }
    return out_bytes;
}
