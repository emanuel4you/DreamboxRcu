package de.dreambox.rcu;

import android.app.Activity;
import android.content.SharedPreferences;
import android.graphics.Color;
import android.graphics.Typeface;
import android.graphics.drawable.GradientDrawable;
import android.os.Bundle;
import android.os.Handler;
import android.os.Looper;
import android.view.Gravity;
import android.view.View;
import android.view.ViewGroup;
import android.widget.Button;
import android.widget.LinearLayout;
import android.widget.ScrollView;
import android.widget.TextView;
import java.util.ArrayList;
import java.util.LinkedHashMap;
import java.util.List;
import java.util.Map;

public class MainActivity extends Activity {
    private static final String PREFS = "dreambox_rcu_prefs";
    private static final String[] COLOR_NAMES = {
        "Rot", "Rose", "Orange", "Gelb", "Limette", "Grün",
        "Aqua", "Olympiablau", "Blau", "Azur", "Lila", "Pink", "Weiß", "Aus"
    };
    private static final int[][] COLOR_RGB = {
        {0xCC, 0x00, 0x00},
        {0xCC, 0x29, 0x29},
        {0xCC, 0x44, 0x00},
        {0xB0, 0x7A, 0x00},
        {0x7A, 0xB0, 0x00},
        {0x00, 0xCC, 0x00},
        {0x00, 0xCC, 0x7A},
        {0x00, 0x95, 0xCC},
        {0x00, 0x00, 0xCC},
        {0x52, 0x52, 0xCC},
        {0x7A, 0x00, 0xCC},
        {0xCC, 0x00, 0x52},
        {0xCC, 0xCC, 0xCC},
        {0x00, 0x00, 0x00}
    };

    private static class RcuDevice {
        String mac;
        String name = "DM Remote";
        boolean connected = false;
        Integer rssi = null;
        Integer battery = null;
        RcuDevice(String mac) { this.mac = mac; }
    }

    private final Map<String, RcuDevice> devices = new LinkedHashMap<>();
    private String selectedMac = null;
    private int bleColorIdx = 11;
    private int irColorIdx = 4;
    private boolean listHaptics = true;

    private LinearLayout deviceListBox;
    private TextView statusText;
    private Button btnScan, btnConnect, btnBleLed, btnIrLed, btnVibrate, btnHaptic;
    private final Handler ui = new Handler(Looper.getMainLooper());

    @Override
    protected void onCreate(Bundle savedInstanceState) {
        super.onCreate(savedInstanceState);
        SharedPreferences sp = getSharedPreferences(PREFS, MODE_PRIVATE);
        bleColorIdx = sp.getInt("bleColorIdx", 0);
        irColorIdx = sp.getInt("irColorIdx", 1);
        listHaptics = sp.getBoolean("listHaptics", true);
        String savedConn = sp.getString("connectedMac", "");
        String savedMacs = sp.getString("knownMacs", "");
        for (String m : savedMacs.split(",")) {
            m = m.trim();
            if (m.length() == 17 && m.startsWith("00:09:34:")) {
                RcuDevice rd = new RcuDevice(m);
                rd.connected = m.equals(savedConn);
                devices.put(m, rd);
                if (selectedMac == null) selectedMac = m;
            }
        }

        LinearLayout root = new LinearLayout(this);
        root.setOrientation(LinearLayout.VERTICAL);
        root.setBackgroundColor(Color.parseColor("#0D1522"));
        root.setPadding(48, 36, 48, 36);

        TextView title = new TextView(this);
        title.setText("DM Fernbedienung (BLE)");
        title.setTextColor(Color.WHITE);
        title.setTextSize(26f);
        title.setTypeface(Typeface.DEFAULT_BOLD);
        root.addView(title);

        statusText = new TextView(this);
        statusText.setText("Bereit.");
        statusText.setTextColor(Color.parseColor("#7CC6FE"));
        statusText.setTextSize(15f);
        statusText.setPadding(0, 6, 0, 20);
        root.addView(statusText);

        LinearLayout content = new LinearLayout(this);
        content.setOrientation(LinearLayout.HORIZONTAL);
        content.setLayoutParams(new LinearLayout.LayoutParams(
                ViewGroup.LayoutParams.MATCH_PARENT, 0, 1f));

        ScrollView scroll = new ScrollView(this);
        scroll.setLayoutParams(new LinearLayout.LayoutParams(0, ViewGroup.LayoutParams.MATCH_PARENT, 1.15f));
        deviceListBox = new LinearLayout(this);
        deviceListBox.setOrientation(LinearLayout.VERTICAL);
        scroll.addView(deviceListBox);
        content.addView(scroll);

        LinearLayout actions = new LinearLayout(this);
        actions.setOrientation(LinearLayout.VERTICAL);
        LinearLayout.LayoutParams ap = new LinearLayout.LayoutParams(0, ViewGroup.LayoutParams.MATCH_PARENT, 1f);
        ap.setMargins(32, 0, 0, 0);
        actions.setLayoutParams(ap);

        btnConnect = makeButton("Verbinden / Trennen");
        btnScan    = makeButton("Erneut suchen (5s)");
        btnBleLed  = makeButton("");
        btnIrLed   = makeButton("");
        btnVibrate = makeButton("Vibration testen");
        btnHaptic  = makeButton("");

        actions.addView(btnConnect);
        actions.addView(btnScan);
        actions.addView(btnBleLed);
        actions.addView(btnIrLed);
        actions.addView(btnVibrate);
        actions.addView(btnHaptic);
        content.addView(actions);
        root.addView(content);
        setContentView(root);

        rebuildDeviceList();
        updateActionLabels();
        updateStatusSummary();

        btnConnect.setOnClickListener(v -> toggleConnect());
        btnScan.setOnClickListener(v -> queryDevices(true));
        btnBleLed.setOnClickListener(v -> cycleLed(false));
        btnIrLed.setOnClickListener(v -> cycleLed(true));
        btnVibrate.setOnClickListener(v -> triggerVibrate());
        btnHaptic.setOnClickListener(v -> {
            listHaptics = !listHaptics;
            getSharedPreferences(PREFS, MODE_PRIVATE).edit().putBoolean("listHaptics", listHaptics).apply();
            updateActionLabels();
        });

        queryDevices(false);
    }

    private Button makeButton(String label) {
        Button b = new Button(this);
        b.setText(label);
        b.setAllCaps(false);
        b.setTextColor(Color.WHITE);
        b.setTextSize(16f);
        b.setGravity(Gravity.START | Gravity.CENTER_VERTICAL);
        b.setPadding(24, 16, 24, 16);
        LinearLayout.LayoutParams lp = new LinearLayout.LayoutParams(
                ViewGroup.LayoutParams.MATCH_PARENT, ViewGroup.LayoutParams.WRAP_CONTENT);
        lp.setMargins(0, 0, 0, 14);
        b.setLayoutParams(lp);
        styleFocusBox(b, false, false);
        b.setOnFocusChangeListener((v, hasFocus) -> styleFocusBox(v, hasFocus, false));
        return b;
    }

    private void styleFocusBox(View v, boolean focused, boolean selected) {
        GradientDrawable gd = new GradientDrawable();
        gd.setCornerRadius(12f);
        gd.setColor(focused ? Color.parseColor("#0077B6") : (selected ? Color.parseColor("#1B2B44") : Color.parseColor("#162235")));
        gd.setStroke(focused ? 4 : 2, focused ? Color.parseColor("#90E0EF") : Color.parseColor("#2A3F5F"));
        v.setBackground(gd);
    }

    private void updateStatusSummary() {
        if (devices.isEmpty()) {
            statusText.setText("Keine RCU gefunden. Taste auf FB drücken und 'Erneut suchen' wählen.");
            return;
        }
        RcuDevice sel = (selectedMac != null) ? devices.get(selectedMac) : null;
        if (sel != null && sel.connected) {
            statusText.setText("Verbunden mit " + sel.mac);
        } else if (selectedMac != null) {
            statusText.setText("Bereit zum Verbinden: " + selectedMac);
        } else {
            statusText.setText(devices.size() + " Fernbedienung(en) gefunden.");
        }
    }

    private void updateActionLabels() {
        btnBleLed.setText("LED-Farbe (Bluetooth): " + COLOR_NAMES[bleColorIdx]);
        btnIrLed.setText("LED-Farbe (IR-Modus): " + COLOR_NAMES[irColorIdx]);
        btnHaptic.setText("Haptisches Feedback in Listen: " + (listHaptics ? "EIN" : "AUS"));
        RcuDevice cur = (selectedMac != null) ? devices.get(selectedMac) : null;
        if (cur != null) {
            btnConnect.setText(cur.connected ? ("Trennen (" + cur.mac + ")") : ("Verbinden (" + cur.mac + ")"));
        } else {
            btnConnect.setText("Verbinden / Trennen");
        }
    }

    private void queryDevices(boolean doScan) {
        statusText.setText(doScan ? "Suche läuft (5 Sekunden) — bitte Taste auf der RCU drücken..." : "Prüfe RCU-Status...");
        btnScan.setEnabled(false);
        new Thread(() -> {
            String raw = BleBridge.nativeQueryDevices(doScan);
            ui.post(() -> {
                btnScan.setEnabled(true);
                parseDevices(raw);
                rebuildDeviceList();
                updateActionLabels();
                updateStatusSummary();
            });
        }).start();
    }

    private void parseDevices(String raw) {
        if (raw == null) return;
        for (String line : raw.split("\n")) {
            String[] p = line.split("\\|", 3);
            if (p.length < 3 || !p[1].startsWith("00:09:34:")) continue;
            String tag = p[0], mac = p[1], val = p[2];
            RcuDevice d = devices.get(mac);
            if (d == null) {
                d = new RcuDevice(mac);
                devices.put(mac, d);
            }
            if ("DEV".equals(tag) && val.startsWith("CONN=")) {
                boolean c = "CONN=1".equals(val);
                if (c) {
                    d.connected = true;
                    getSharedPreferences(PREFS, MODE_PRIVATE).edit().putString("connectedMac", mac).apply();
                }
            } else if ("NAME".equals(tag) && !val.trim().isEmpty()) {
                d.name = val.trim();
            } else if ("RSSI".equals(tag)) {
                try { d.rssi = Integer.parseInt(val.trim()); } catch (Exception ignored) {}
            } else if ("BAT".equals(tag)) {
                try { d.battery = Integer.parseInt(val.trim()); } catch (Exception ignored) {}
}
}
if (selectedMac == null && !devices.isEmpty()) {
selectedMac = devices.keySet().iterator().next();
}
if (!devices.isEmpty()) {
StringBuilder sb = new StringBuilder();
for (String m : devices.keySet()) {
if (sb.length() > 0) sb.append(",");
sb.append(m);
}
getSharedPreferences(PREFS, MODE_PRIVATE).edit().putString("knownMacs", sb.toString()).apply();
}
}
private void rebuildDeviceList() {
deviceListBox.removeAllViews();
List<RcuDevice> list = new ArrayList<RcuDevice>(devices.values());
for (RcuDevice d : list) {
LinearLayout card = new LinearLayout(this);
card.setOrientation(LinearLayout.VERTICAL);
card.setPadding(24, 18, 24, 18);
card.setFocusable(true);
card.setClickable(true);
LinearLayout.LayoutParams lp = new LinearLayout.LayoutParams(
ViewGroup.LayoutParams.MATCH_PARENT, ViewGroup.LayoutParams.WRAP_CONTENT);
lp.setMargins(0, 0, 0, 14);
card.setLayoutParams(lp);
TextView t1 = new TextView(this);
t1.setText(d.name + "   [" + (d.connected ? "Verbunden" : "Nicht verbunden") + "]");
t1.setTextColor(d.connected ? Color.parseColor("#4ADE80") : Color.WHITE);
t1.setTextSize(17f);
t1.setTypeface(Typeface.DEFAULT_BOLD);
String sub = d.mac;
if (d.rssi != null) sub += "   •   " + d.rssi + " dBm";
if (d.battery != null) sub += "   •   Akku " + d.battery + "%";
TextView t2 = new TextView(this);
t2.setText(sub);
t2.setTextColor(Color.parseColor("#B0C4DE"));
t2.setTextSize(14f);
t2.setPadding(0, 4, 0, 0);
card.addView(t1);
card.addView(t2);
boolean isSel = d.mac.equals(selectedMac);
styleFocusBox(card, false, isSel);
card.setOnFocusChangeListener((v, hasFocus) -> {
styleFocusBox(v, hasFocus, d.mac.equals(selectedMac));
if (hasFocus && !d.mac.equals(selectedMac)) {
selectedMac = d.mac;
updateActionLabels();
updateStatusSummary();
if (listHaptics && d.connected) {
new Thread(() -> BleBridge.nativeVibrate(d.mac)).start();
}
}
});
card.setOnClickListener(v -> {
selectedMac = d.mac;
updateActionLabels();
toggleConnect();
});
deviceListBox.addView(card);
}
}
private void toggleConnect() {
if (selectedMac == null) return;
final RcuDevice d = devices.get(selectedMac);
if (d == null) return;
final boolean target = !d.connected;
final String mac = d.mac;
btnConnect.setEnabled(false);
statusText.setText((target ? "Verbinde mit " : "Trenne ") + mac + "...");
new Thread(() -> {
int rc = BleBridge.nativeConnect(mac, target);
if (target && rc == 0) {
try { Thread.sleep(400); } catch (InterruptedException ignored) {}
BleBridge.nativeVibrate(mac);
}
ui.post(() -> {
btnConnect.setEnabled(true);
d.connected = target;
getSharedPreferences(PREFS, MODE_PRIVATE).edit().putString("connectedMac", target ? mac : "").apply();
rebuildDeviceList();
updateActionLabels();
statusText.setText(target ? ("Verbunden mit " + mac) : ("Getrennt von " + mac));
});
}).start();
}
private void cycleLed(boolean irMode) {
if (irMode) {
irColorIdx = (irColorIdx + 1) % COLOR_NAMES.length;
getSharedPreferences(PREFS, MODE_PRIVATE).edit().putInt("irColorIdx", irColorIdx).apply();
} else {
bleColorIdx = (bleColorIdx + 1) % COLOR_NAMES.length;
getSharedPreferences(PREFS, MODE_PRIVATE).edit().putInt("bleColorIdx", bleColorIdx).apply();
}
updateActionLabels();
if (selectedMac != null) {
final String mac = selectedMac;
final int[] col = irMode ? COLOR_RGB[irColorIdx] : COLOR_RGB[bleColorIdx];
final String cname = irMode ? COLOR_NAMES[irColorIdx] : COLOR_NAMES[bleColorIdx];
new Thread(() -> {
int rc = BleBridge.nativeSetLed(mac, irMode, col[0], col[1], col[2]);
ui.post(() -> statusText.setText("LED (" + (irMode ? "IR" : "BT") + " → " + cname + "): rc=" + rc));
}).start();
}
}
private void triggerVibrate() {
if (selectedMac == null) return;
final String mac = selectedMac;
new Thread(() -> {
int rc = BleBridge.nativeVibrate(mac);
ui.post(() -> statusText.setText("Vibration an " + mac + ": rc=" + rc));
}).start();
}
}
