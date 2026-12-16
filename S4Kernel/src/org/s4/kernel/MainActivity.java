package org.s4.kernel;

import android.app.Activity;
import android.app.AlertDialog;
import android.graphics.Typeface;
import android.os.Bundle;
import android.os.Handler;
import android.os.Looper;
import android.os.SystemProperties;
import android.view.View;
import android.view.ViewGroup;
import android.widget.AdapterView;
import android.widget.ArrayAdapter;
import android.widget.Button;
import android.widget.CheckBox;
import android.widget.LinearLayout;
import android.widget.ScrollView;
import android.widget.SeekBar;
import android.widget.Spinner;
import android.widget.TextView;
import android.widget.Toast;

import java.io.BufferedReader;
import java.io.FileReader;
import java.util.ArrayList;
import java.util.List;

/**
 * Kernel tuning UI for the Galaxy S4 (jflte).
 *
 * The app never touches sysfs for writing. It stores the chosen values in
 * persist.s4k.* properties and bumps sys.s4k.apply; init then runs
 * /vendor/bin/s4_kernelctl.sh as root, which validates and applies them.
 */
public class MainActivity extends Activity {
    private static final String CPU = "/sys/devices/system/cpu/";
    private static final String KGSL = "/sys/class/kgsl/kgsl-3d0/";
    private static final String MCLK = "/sys/module/acpuclock_krait/parameters/mclk";
    private static final String BOOST = "/sys/module/cpu_boost/parameters/";

    // Voltage offset range: -150 mV .. +50 mV in 12.5 mV steps.
    private static final int UV_MIN = -150000;
    private static final int UV_STEP = 12500;
    private static final int UV_STEPS = 16;

    private final Handler mHandler = new Handler(Looper.getMainLooper());
    private TextView mStatus;
    private Spinner mCpuMax, mCpuMin, mGov, mHispeed, mBoostFreq, mGpuMax, mGpuGov, mIo;
    private SeekBar mUv, mBoostMs;
    private TextView mUvLabel, mBoostMsLabel;
    private CheckBox mOnBoot;
    private List<String> mFreqs = new ArrayList<>();
    private List<String> mGpuFreqs = new ArrayList<>();

    @Override
    protected void onCreate(Bundle b) {
        super.onCreate(b);
        mFreqs = split(read(CPU + "cpu0/cpufreq/scaling_available_frequencies"));
        mGpuFreqs = split(read(KGSL + "gpu_available_frequencies"));
        List<String> govs = split(read(CPU + "cpu0/cpufreq/scaling_available_governors"));

        LinearLayout root = new LinearLayout(this);
        root.setOrientation(LinearLayout.VERTICAL);
        int pad = dp(14);
        root.setPadding(pad, pad, pad, pad);

        mStatus = new TextView(this);
        mStatus.setTypeface(Typeface.MONOSPACE);
        mStatus.setTextSize(13);
        header(root, "Состояние");
        root.addView(mStatus);

        header(root, "Процессор");
        mCpuMax = spinner(root, "Максимальная частота", mhz(mFreqs), mFreqs,
                prop("cpu_max", "1890000"));
        mCpuMin = spinner(root, "Минимальная частота", mhz(mFreqs), mFreqs,
                prop("cpu_min", "384000"));
        mGov = spinner(root, "Регулятор (governor)", govs, govs, prop("gov", "interactive"));
        mHispeed = spinner(root, "Interactive: частота рывка (hispeed)", mhz(mFreqs), mFreqs,
                prop("hispeed", "1134000"));

        header(root, "Напряжение процессора");
        mUvLabel = label(root, "");
        mUv = new SeekBar(this);
        mUv.setMax(UV_STEPS);
        int uv = parse(prop("uv", "0"), 0);
        mUv.setProgress((uv - UV_MIN) / UV_STEP);
        mUv.setOnSeekBarChangeListener(new SimpleSeek() {
            @Override public void onProgressChanged(SeekBar s, int p, boolean u) { updateUvLabel(); }
        });
        root.addView(mUv);
        label(root, "Минус = андервольт (холоднее, может вызвать перезагрузки), "
                + "плюс = больше напряжения для стабильного разгона. Ядро не пустит выше 1,3 В.");
        updateUvLabel();

        header(root, "Буст при касании (input boost)");
        List<String> bLabels = new ArrayList<>();
        List<String> bValues = new ArrayList<>();
        bLabels.add("Выключен");
        bValues.add("0");
        bLabels.addAll(mhz(mFreqs));
        bValues.addAll(mFreqs);
        mBoostFreq = spinner(root, "Частота при касании", bLabels, bValues,
                prop("boost_freq", "1134000"));
        mBoostMsLabel = label(root, "");
        mBoostMs = new SeekBar(this);
        mBoostMs.setMax(300);
        mBoostMs.setProgress(parse(prop("boost_ms", "40"), 40));
        mBoostMs.setOnSeekBarChangeListener(new SimpleSeek() {
            @Override public void onProgressChanged(SeekBar s, int p, boolean u) { updateBoostLabel(); }
        });
        root.addView(mBoostMs);
        updateBoostLabel();

        header(root, "Графика (GPU Adreno 320)");
        List<String> gLabels = new ArrayList<>();
        for (String f : mGpuFreqs) gLabels.add((parse(f, 0) / 1000000) + " МГц");
        mGpuMax = spinner(root, "Максимальная частота GPU", gLabels, mGpuFreqs,
                prop("gpu_max", mGpuFreqs.isEmpty() ? "" : mGpuFreqs.get(0)));
        List<String> gg = new ArrayList<>();
        gg.add("ondemand");
        gg.add("performance");
        mGpuGov = spinner(root, "Регулятор GPU", gg, gg, prop("gpu_gov", "ondemand"));

        header(root, "Память (I/O)");
        List<String> io = new ArrayList<>();
        io.add("noop");
        io.add("deadline");
        mIo = spinner(root, "Планировщик ввода-вывода", io, io, prop("io_sched", "noop"));

        header(root, "Применение");
        mOnBoot = new CheckBox(this);
        mOnBoot.setText("Применять разгон и напряжение при загрузке");
        mOnBoot.setChecked("1".equals(prop("apply_on_boot", "0")));
        root.addView(mOnBoot);
        label(root, "Включай только после проверки, что настройки стабильны. "
                + "Если телефон не загрузится до конца, на следующей загрузке всё сбросится само.");

        Button apply = new Button(this);
        apply.setText("Применить");
        apply.setOnClickListener(v -> confirmApply());
        root.addView(apply);

        Button reset = new Button(this);
        reset.setText("Сбросить на заводские");
        reset.setOnClickListener(v -> resetDefaults());
        root.addView(reset);

        String last = prop("last_reset", "");
        if (!last.isEmpty()) {
            label(root, "Последний автосброс после неудачной загрузки: " + last);
        }

        ScrollView sv = new ScrollView(this);
        sv.addView(root);
        setContentView(sv);
    }

    @Override
    protected void onResume() {
        super.onResume();
        mHandler.post(mTick);
    }

    @Override
    protected void onPause() {
        super.onPause();
        mHandler.removeCallbacks(mTick);
    }

    private final Runnable mTick = new Runnable() {
        @Override public void run() {
            updateStatus();
            mHandler.postDelayed(this, 1000);
        }
    };

    private void updateStatus() {
        StringBuilder sb = new StringBuilder();
        for (int c = 0; c < 4; c++) {
            String online = c == 0 ? "1" : read(CPU + "cpu" + c + "/online").trim();
            String f = read(CPU + "cpu" + c + "/cpufreq/scaling_cur_freq").trim();
            sb.append("CPU").append(c).append(": ")
              .append("1".equals(online) && !f.isEmpty() ? (parse(f, 0) / 1000) + " МГц" : "выкл")
              .append('\n');
        }
        sb.append("Регулятор: ").append(read(CPU + "cpu0/cpufreq/scaling_governor").trim()).append('\n');
        sb.append("Лимит: ").append(parse(read(CPU + "cpu0/cpufreq/scaling_max_freq").trim(), 0) / 1000)
          .append(" МГц\n");
        int mclk = parse(read(MCLK).trim(), 0);
        sb.append("Сдвиг напряжения: ").append(mv(mclk)).append('\n');
        String bf = read(BOOST + "input_boost_freq").trim();
        sb.append("Буст при касании: ").append(bf.isEmpty() ? "нет в ядре"
                : ("0".equals(bf) ? "выкл" : parse(bf, 0) / 1000 + " МГц")).append('\n');
        sb.append("GPU: ").append(parse(read(KGSL + "gpuclk").trim(), 0) / 1000000).append(" / ")
          .append(parse(read(KGSL + "max_gpuclk").trim(), 0) / 1000000).append(" МГц, ")
          .append(gpuLoad()).append('\n');
        sb.append("Температура CPU: ").append(temp()).append('\n');
        mStatus.setText(sb.toString());
    }

    private String gpuLoad() {
        List<String> v = split(read(KGSL + "gpubusy"));
        if (v.size() < 2) return "?";
        long busy = parse(v.get(0), 0), total = parse(v.get(1), 0);
        return total > 0 ? (busy * 100 / total) + "% нагрузки" : "0% нагрузки";
    }

    private String temp() {
        String t = read("/sys/class/thermal/thermal_zone0/temp").trim();
        int v = parse(t, -1);
        if (v < 0) return "?";
        if (v > 1000) v /= 1000;
        return v + " °C";
    }

    private void confirmApply() {
        int uv = UV_MIN + mUv.getProgress() * UV_STEP;
        int max = parse(sel(mCpuMax), 0);
        if (uv < 0 || max > 1890000) {
            new AlertDialog.Builder(this)
                .setTitle("Разгон / андервольт")
                .setMessage("Нестабильные настройки могут вызвать зависание или перезагрузку. "
                        + "Данные не пострадают. Проверь стабильность под нагрузкой, "
                        + "прежде чем включать «Применять при загрузке».")
                .setPositiveButton("Применить", (d, w) -> apply())
                .setNegativeButton("Отмена", null)
                .show();
        } else {
            apply();
        }
    }

    private void apply() {
        set("cpu_max", sel(mCpuMax));
        set("cpu_min", sel(mCpuMin));
        set("gov", sel(mGov));
        set("hispeed", sel(mHispeed));
        set("uv", String.valueOf(UV_MIN + mUv.getProgress() * UV_STEP));
        set("boost_freq", sel(mBoostFreq));
        set("boost_ms", String.valueOf(mBoostMs.getProgress()));
        set("gpu_max", sel(mGpuMax));
        set("gpu_gov", sel(mGpuGov));
        set("io_sched", sel(mIo));
        set("apply_on_boot", mOnBoot.isChecked() ? "1" : "0");
        SystemProperties.set("sys.s4k.apply", String.valueOf(System.currentTimeMillis()));
        Toast.makeText(this, "Применено", Toast.LENGTH_SHORT).show();
    }

    private void resetDefaults() {
        for (String k : new String[] {"cpu_max", "cpu_min", "gov", "hispeed", "uv", "boost_freq",
                "boost_ms", "gpu_max", "gpu_gov", "io_sched", "apply_on_boot"}) {
            SystemProperties.set("persist.s4k." + k, "");
        }
        SystemProperties.set("sys.s4k.apply", String.valueOf(System.currentTimeMillis()));
        Toast.makeText(this, "Сброшено на заводские", Toast.LENGTH_SHORT).show();
        recreate();
    }

    // ---- helpers ----

    private void updateUvLabel() {
        mUvLabel.setText("Сдвиг напряжения: " + mv(UV_MIN + mUv.getProgress() * UV_STEP));
    }

    private void updateBoostLabel() {
        mBoostMsLabel.setText("Длительность буста: " + mBoostMs.getProgress() + " мс");
    }

    private static String mv(int uv) {
        String s = String.format("%.1f мВ", uv / 1000f);
        return uv > 0 ? "+" + s : s;
    }

    private String prop(String key, String def) {
        String v = SystemProperties.get("persist.s4k." + key, "");
        return v.isEmpty() ? def : v;
    }

    private void set(String key, String value) {
        SystemProperties.set("persist.s4k." + key, value == null ? "" : value);
    }

    private static String sel(Spinner s) {
        @SuppressWarnings("unchecked")
        List<String> values = (List<String>) s.getTag();
        int i = s.getSelectedItemPosition();
        return values != null && i >= 0 && i < values.size() ? values.get(i) : "";
    }

    private Spinner spinner(LinearLayout root, String title, List<String> labels,
            List<String> values, String current) {
        label(root, title);
        Spinner s = new Spinner(this);
        ArrayAdapter<String> a = new ArrayAdapter<>(this,
                android.R.layout.simple_spinner_item, labels);
        a.setDropDownViewResource(android.R.layout.simple_spinner_dropdown_item);
        s.setAdapter(a);
        s.setTag(values);
        int idx = values.indexOf(current);
        if (idx >= 0) s.setSelection(idx);
        root.addView(s);
        return s;
    }

    private void header(LinearLayout root, String text) {
        TextView t = new TextView(this);
        t.setText(text);
        t.setTextSize(18);
        t.setTypeface(Typeface.DEFAULT_BOLD);
        t.setPadding(0, dp(16), 0, dp(4));
        root.addView(t);
    }

    private TextView label(LinearLayout root, String text) {
        TextView t = new TextView(this);
        t.setText(text);
        t.setPadding(0, dp(6), 0, 0);
        root.addView(t, new LinearLayout.LayoutParams(
                ViewGroup.LayoutParams.MATCH_PARENT, ViewGroup.LayoutParams.WRAP_CONTENT));
        return t;
    }

    private int dp(int v) {
        return (int) (v * getResources().getDisplayMetrics().density);
    }

    private static List<String> mhz(List<String> khz) {
        List<String> out = new ArrayList<>();
        for (String f : khz) out.add((parse(f, 0) / 1000) + " МГц");
        return out;
    }

    private static List<String> split(String s) {
        List<String> out = new ArrayList<>();
        for (String p : s.trim().split("\\s+")) if (!p.isEmpty()) out.add(p);
        return out;
    }

    private static int parse(String s, int def) {
        try {
            return Integer.parseInt(s.trim());
        } catch (Exception e) {
            return def;
        }
    }

    private static String read(String path) {
        try (BufferedReader r = new BufferedReader(new FileReader(path))) {
            StringBuilder sb = new StringBuilder();
            String line;
            while ((line = r.readLine()) != null) sb.append(line).append('\n');
            return sb.toString();
        } catch (Exception e) {
            return "";
        }
    }

    private abstract static class SimpleSeek implements SeekBar.OnSeekBarChangeListener {
        @Override public void onStartTrackingTouch(SeekBar s) {}
        @Override public void onStopTrackingTouch(SeekBar s) {}
    }
}
