package com.eminence.mumobile;

import android.app.Activity;
import android.content.Intent;
import android.content.SharedPreferences;
import android.graphics.Color;
import android.graphics.Typeface;
import android.os.Bundle;
import android.os.Handler;
import android.os.Looper;
import android.text.InputType;
import android.view.Gravity;
import android.view.ViewGroup;
import android.view.WindowManager;
import android.widget.Button;
import android.view.View;
import android.graphics.drawable.GradientDrawable;
import android.widget.FrameLayout;
import android.widget.EditText;
import android.widget.LinearLayout;
import android.widget.ProgressBar;
import android.widget.TextView;


import java.io.BufferedInputStream;
import java.io.BufferedReader;
import java.io.File;
import java.io.FileInputStream;
import java.io.FileOutputStream;
import java.io.IOException;
import java.io.InputStream;
import java.io.InputStreamReader;
import java.io.OutputStream;
import java.io.OutputStreamWriter;
import java.io.Writer;
import java.net.HttpURLConnection;
import java.net.URL;
import java.nio.charset.StandardCharsets;
import java.util.ArrayList;
import java.util.List;
import java.util.zip.ZipEntry;
import java.util.zip.ZipInputStream;

/**
 * MU Eminence Mobile: first screen.
 *
 * Downloads and installs the game files (the same Data/ the PC client uses, with the original
 * Lorencia) into the app's external files folder on the first run, lets the player choose the
 * server address, writes it into config.ini and then starts the game (SDLActivity -> libmain.so,
 * the PC client compiled for Android).
 */
public class LauncherActivity extends Activity {

    /** Base game files published by the build (GitHub Releases), reachable from any network. */
    private static final String DATA_URL =
            "https://github.com/patricklivia/MuMain/releases/download/android-dados/MU-Eminence-Data.zip";
    private static final String DATA_MARKER = "eminence-data.ok";
    /**
     * The Eminence client's own Data (custom items, interface, server names...), the same package
     * the PC builds with GERAR-DATA-MOBILE (original Lorencia). First from GitHub Releases, if it
     * was uploaded there; otherwise from the PC's data server on the home network.
     */
    private static final String EMINENCE_URL =
            "https://www.mueminence.com.br/mobile/Data.zip";
    private static final String EMINENCE_MARKER = "eminence-pc-data.ok";
    /** Sounds and music (Data/Sound, Data/Music), a separate package so the big data zip stays as is. */
    private static final String SOUNDS_URL =
            "https://github.com/patricklivia/MuMain/releases/download/eminence-sons/Sons.zip";
    private static final String SOUNDS_MARKER = "eminence-sons.ok";
    /** The phone's item tables are the published ones again (see ItemTables). */
    private static final String ITEMS_MARKER = "eminence-itens-v1.ok";
    private static final String DEFAULT_PC = "192.168.15.90";
    private static final String DEFAULT_HOST = "179.199.147.193";
    private static final String DEFAULT_PORT = "44406";

    private final Handler ui = new Handler(Looper.getMainLooper());
    private TextView status;
    private ProgressBar progress;
    private EditText hostField;
    private EditText portField;
    private Button playButton;
    private volatile boolean busy;
    private int graphics;
    private boolean graphicsPicked;
    private View graphicsRow;
    private final Button[] graphicsButtons = new Button[3];

    private void paintGraphics() {
        for (int i = 0; i < graphicsButtons.length; i++) {
            if (graphicsButtons[i] != null) {
                boolean on = i == graphics;
                graphicsButtons[i].setTextColor(on ? Color.rgb(255, 226, 150) : Color.rgb(190, 175, 150));
                graphicsButtons[i].setBackground(goldBox(on ? Color.argb(220, 130, 16, 14) : Color.argb(150, 20, 10, 8)));
                graphicsButtons[i].setAlpha(on ? 1f : 0.8f);
            }
        }
    }

    @Override
    protected void onCreate(Bundle savedInstanceState) {
        super.onCreate(savedInstanceState);
        getWindow().addFlags(WindowManager.LayoutParams.FLAG_KEEP_SCREEN_ON);
        buildScreen();
        refreshButton();
        status.setText("Procurando atualização...");
        playButton.setVisibility(View.INVISIBLE);
        graphicsRow.setVisibility(View.GONE);
        // Like the PC launcher: first the app itself, then the game files.
        new Thread(() -> {
            int remote = remoteVersion();
            ui.post(() -> {
                if (remote > localVersion()) {
                    offerAppUpdate(remote);
                } else {
                    playButton.setVisibility(View.VISIBLE);
                    graphicsRow.setVisibility(View.VISIBLE);
                    refreshButton();
                    continueStart();
                }
            });
        }, "eminence-app-update").start();
    }

    private static final String APP_VERSION_URL =
            "https://github.com/patricklivia/MuMain/releases/download/android/versao.txt";
    private static final String APP_APK_URL =
            "https://github.com/patricklivia/MuMain/releases/download/android/MU-Eminence-Android.apk";

    private int localVersion() {
        try {
            return (int) getPackageManager().getPackageInfo(getPackageName(), 0).getLongVersionCode();
        } catch (Exception e) {
            return Integer.MAX_VALUE;
        }
    }

    /** The versionCode published with the newest APK, or 0 when offline / not published. */
    private int remoteVersion() {
        try {
            HttpURLConnection c = (HttpURLConnection) new URL(APP_VERSION_URL).openConnection();
            c.setInstanceFollowRedirects(true);
            c.setConnectTimeout(4000);
            c.setReadTimeout(4000);
            if (c.getResponseCode() != 200) {
                return 0;
            }
            try (BufferedReader r = new BufferedReader(new InputStreamReader(c.getInputStream(), StandardCharsets.UTF_8))) {
                String line = r.readLine();
                return line == null ? 0 : Integer.parseInt(line.trim());
            }
        } catch (Exception e) {
            return 0;
        }
    }

    private void offerAppUpdate(int remote) {
        status.setText("Nova versão do app disponível. Toque para atualizar (o jogo e a conta continuam iguais).");
        playButton.setText("ATUALIZAR O APP");
        playButton.setEnabled(true);
        playButton.setVisibility(View.VISIBLE);
        playButton.setOnClickListener(v -> {
            playButton.setEnabled(false);
            new Thread(() -> {
                try {
                    File apk = UpdateProvider.updateFile(this);
                    //noinspection ResultOfMethodCallIgnored
                    apk.delete();
                    File got = download(APP_APK_URL, UpdateProvider.FILE_NAME, "Baixando a atualização");
                    ui.post(() -> installUpdate(got));
                } catch (Exception e) {
                    ui.post(() -> {
                        status.setText("Falha ao baixar a atualização: " + e.getMessage());
                        playButton.setEnabled(true);
                    });
                }
            }, "eminence-app-download").start();
        });
    }

    private void installUpdate(File apk) {
        if (android.os.Build.VERSION.SDK_INT >= 26 && !getPackageManager().canRequestPackageInstalls()) {
            status.setText("Permita instalar atualizações do MU Eminence e volte aqui.");
            startActivity(new Intent(android.provider.Settings.ACTION_MANAGE_UNKNOWN_APP_SOURCES,
                    android.net.Uri.parse("package:" + getPackageName())));
            playButton.setEnabled(true);
            return;
        }
        Intent intent = new Intent(Intent.ACTION_VIEW);
        intent.setDataAndType(android.net.Uri.parse("content://" + UpdateProvider.AUTHORITY + "/" + UpdateProvider.FILE_NAME),
                "application/vnd.android.package-archive");
        intent.addFlags(Intent.FLAG_GRANT_READ_URI_PERMISSION | Intent.FLAG_ACTIVITY_NEW_TASK);
        startActivity(intent);
        status.setText("Confirme a instalação. Depois abra o jogo de novo.");
        playButton.setEnabled(true);
    }

    private void continueStart() {
        if (dataInstalled() && eminenceInstalled()) {
            // Already installed: no launcher screen, straight into the game (quality and interface
            // size are changed inside the game, MENU > OPÇÕES). The screen only stays when the
            // Eminence files changed and need downloading.
            status.setText("Entrando no Eminence...");
            playButton.setEnabled(false);
            playButton.setVisibility(View.INVISIBLE);
            graphicsRow.setVisibility(View.GONE);
            checkForUpdate(true);
        } else {
            checkForUpdate(false);
        }
    }

    /**
     * When the Eminence files on GitHub change (new items, maps...), their size changes too: forget
     * the installed copy so the button downloads the new one. Without internet nothing changes.
     */
    private void checkForUpdate(boolean thenPlay) {
        if (!eminenceInstalled()) {
            return;
        }
        new Thread(() -> {
            boolean updating = false;
            try {
                HttpURLConnection connection = (HttpURLConnection) new URL(EMINENCE_URL).openConnection();
                connection.setRequestMethod("HEAD");
                connection.setInstanceFollowRedirects(true);
                connection.setConnectTimeout(4000);
                connection.setReadTimeout(4000);
                long remote = connection.getResponseCode() == 200 ? connection.getContentLengthLong() : -1;
                connection.disconnect();
                if (remote > 0) {
                    File marker = new File(gameDir(), EMINENCE_MARKER);
                    String text;
                    try (BufferedReader reader = new BufferedReader(new InputStreamReader(new FileInputStream(marker), StandardCharsets.UTF_8))) {
                        text = reader.readLine();
                    }
                    if (text != null && !text.trim().equals("size=" + remote)) {
                        //noinspection ResultOfMethodCallIgnored
                        marker.delete();
                        updating = true;
                        ui.post(() -> {
                            refreshButton();
                            playButton.setVisibility(View.VISIBLE);
                            graphicsRow.setVisibility(View.VISIBLE);
                            playButton.setEnabled(true);
                            playButton.setText("ATUALIZAR ARQUIVOS E JOGAR");
                            status.setText("Tem atualização dos arquivos do Eminence (itens, mapas...).");
                        });
                    }
                }
            } catch (Exception ignored) {
                // offline: keep what is installed
            }
            if (thenPlay && !updating) {
                ui.post(() -> {
                    playButton.setEnabled(true);
                    onPlay();
                });
            }
        }, "eminence-update-check").start();
    }

    private File gameDir() {
        File dir = getExternalFilesDir(null);
        return dir != null ? dir : getFilesDir();
    }

    private boolean eminenceInstalled() {
        return new File(gameDir(), EMINENCE_MARKER).exists();
    }

    private boolean soundsInstalled() {
        // a failed try (package not published yet) does not block the game; it tries again next start
        return new File(gameDir(), SOUNDS_MARKER).exists() || soundsTriedThisRun;
    }

    private boolean soundsTriedThisRun;

    private boolean dataInstalled() {
        File dir = gameDir();
        return new File(dir, DATA_MARKER).exists() && new File(dir, "fonts").isDirectory();
    }

    private void buildScreen() {
        int pad = dp(24);
        LinearLayout root = new LinearLayout(this);
        root.setOrientation(LinearLayout.VERTICAL);
        root.setGravity(Gravity.CENTER);
        root.setPadding(pad, dp(10), pad, dp(14));

        // Same art as the site: the Eminence fortress behind, the emblem on top, a dark fade at the
        // bottom so the buttons read well.
        FrameLayout frame = new FrameLayout(this);
        frame.setBackgroundColor(Color.rgb(12, 10, 8));
        android.widget.ImageView art = new android.widget.ImageView(this);
        art.setScaleType(android.widget.ImageView.ScaleType.CENTER_CROP);
        android.graphics.Bitmap bg = asset("ui/launcher_bg.jpg");
        if (bg != null) {
            art.setImageBitmap(bg);
        }
        frame.addView(art, new FrameLayout.LayoutParams(ViewGroup.LayoutParams.MATCH_PARENT, ViewGroup.LayoutParams.MATCH_PARENT));
        View fade = new View(this);
        fade.setBackground(new GradientDrawable(GradientDrawable.Orientation.TOP_BOTTOM,
                new int[]{Color.argb(40, 0, 0, 0), Color.argb(120, 0, 0, 0), Color.argb(225, 8, 4, 4)}));
        frame.addView(fade, new FrameLayout.LayoutParams(ViewGroup.LayoutParams.MATCH_PARENT, ViewGroup.LayoutParams.MATCH_PARENT));
        frame.addView(root, new FrameLayout.LayoutParams(ViewGroup.LayoutParams.MATCH_PARENT, ViewGroup.LayoutParams.MATCH_PARENT));

        android.widget.ImageView title = new android.widget.ImageView(this);
        android.graphics.Bitmap logo = asset("ui/launcher_logo.webp");
        if (logo != null) {
            title.setImageBitmap(logo);
        }
        title.setAdjustViewBounds(true);
        root.addView(title, new LinearLayout.LayoutParams(ViewGroup.LayoutParams.WRAP_CONTENT, dp(130)));

        TextView subtitle = new TextView(this);
        String shownVersion = "";
        try {
            shownVersion = "  •  v" + getPackageManager().getPackageInfo(getPackageName(), 0).versionName;
        } catch (Exception ignored) {
            // no version on screen
        }
        subtitle.setText("SEASON 6  •  MOBILE" + shownVersion.toUpperCase());
        subtitle.setTextColor(Color.rgb(226, 182, 92));
        subtitle.setTypeface(Typeface.SERIF, Typeface.BOLD);
        subtitle.setLetterSpacing(0.15f);
        subtitle.setShadowLayer(6f, 0f, 2f, Color.BLACK);
        subtitle.setGravity(Gravity.CENTER);
        subtitle.setPadding(0, 0, 0, dp(10));
        root.addView(subtitle);

        SharedPreferences prefs = getSharedPreferences("eminence", MODE_PRIVATE);

        LinearLayout row = new LinearLayout(this);
        row.setOrientation(LinearLayout.HORIZONTAL);
        row.setGravity(Gravity.CENTER);
        hostField = field("Endereço do servidor (IP)", prefs.getString("host", DEFAULT_HOST), InputType.TYPE_CLASS_TEXT | InputType.TYPE_TEXT_VARIATION_URI);
        portField = field("Porta", prefs.getString("port", DEFAULT_PORT), InputType.TYPE_CLASS_NUMBER);
        row.addView(hostField, new LinearLayout.LayoutParams(dp(260), ViewGroup.LayoutParams.WRAP_CONTENT));
        row.addView(portField, new LinearLayout.LayoutParams(dp(110), ViewGroup.LayoutParams.WRAP_CONTENT));
        // The server is fixed (the Eminence VPS); the address row stays hidden. Holding the title for a
        // few seconds shows it again, for tests on another server.
        row.setVisibility(View.GONE);
        title.setOnLongClickListener(v -> {
            row.setVisibility(row.getVisibility() == View.VISIBLE ? View.GONE : View.VISIBLE);
            return true;
        });
        root.addView(row);

        // Graphics: Alto (all effects, 60 FPS), Médio (lighter, 45 FPS), Leve (weak phones / battery, 30 FPS).
        LinearLayout quality = new LinearLayout(this);
        quality.setOrientation(LinearLayout.HORIZONTAL);
        quality.setGravity(Gravity.CENTER);
        TextView label = new TextView(this);
        label.setText("Gráfico: ");
        label.setTextColor(Color.rgb(226, 182, 92));
        label.setShadowLayer(4f, 0f, 1f, Color.BLACK);
        quality.addView(label);
        String[] names = {"ALTO", "MÉDIO", "LEVE"};
        // Celular fraco comeca no Leve; celular bom no Alto (o grafico de sempre).
        graphics = prefs.contains("graphics") ? prefs.getInt("graphics", 0) : (GameActivity.isWeakDevice(this) ? 2 : 0);
        for (int i = 0; i < names.length; i++) {
            final int level = i;
            Button option = new Button(this);
            option.setText(names[i]);
            option.setAllCaps(false);
            option.setTextColor(Color.rgb(240, 214, 150));
            option.setBackground(goldBox(Color.argb(150, 20, 10, 8)));
            option.setOnClickListener(v -> {
                graphics = level;
                graphicsPicked = true;
                getSharedPreferences("eminence", MODE_PRIVATE).edit().putInt("graphics", level).apply();
                paintGraphics();
            });
            graphicsButtons[i] = option;
            LinearLayout.LayoutParams op = new LinearLayout.LayoutParams(dp(92), dp(40));
            op.setMargins(dp(4), 0, dp(4), 0);
            quality.addView(option, op);
        }
        root.addView(quality);
        graphicsRow = quality;
        paintGraphics();

        progress = new ProgressBar(this, null, android.R.attr.progressBarStyleHorizontal);
        progress.setMax(1000);
        progress.setProgress(0);
        LinearLayout.LayoutParams barParams = new LinearLayout.LayoutParams(dp(380), dp(18));
        barParams.topMargin = dp(16);
        root.addView(progress, barParams);

        status = new TextView(this);
        status.setTextColor(Color.rgb(235, 225, 205));
        status.setShadowLayer(4f, 0f, 1f, Color.BLACK);
        status.setGravity(Gravity.CENTER);
        status.setPadding(0, dp(8), 0, dp(8));
        root.addView(status);

        playButton = new Button(this);
        playButton.setTextSize(17);
        playButton.setTextColor(Color.rgb(250, 226, 160));
        playButton.setTypeface(Typeface.SERIF, Typeface.BOLD);
        playButton.setBackground(goldBox(Color.argb(235, 130, 16, 14)));
        playButton.setOnClickListener(v -> onPlay());
        root.addView(playButton, new LinearLayout.LayoutParams(dp(320), dp(50)));
        progress.setProgressTintList(android.content.res.ColorStateList.valueOf(Color.rgb(200, 30, 24)));

        setContentView(frame);
    }

    private GradientDrawable goldBox(int fill) {
        GradientDrawable box = new GradientDrawable();
        box.setColor(fill);
        box.setStroke(dp(1), Color.rgb(214, 168, 74));
        box.setCornerRadius(dp(6));
        return box;
    }

    private android.graphics.Bitmap asset(String path) {
        try (InputStream in = getAssets().open(path)) {
            return android.graphics.BitmapFactory.decodeStream(in);
        } catch (Exception e) {
            return null;
        }
    }

    private EditText field(String hint, String value, int inputType) {
        EditText edit = new EditText(this);
        edit.setHint(hint);
        edit.setText(value);
        edit.setSingleLine(true);
        edit.setInputType(inputType);
        edit.setTextColor(Color.WHITE);
        edit.setHintTextColor(Color.GRAY);
        return edit;
    }

    private int dp(int value) {
        return Math.round(value * getResources().getDisplayMetrics().density);
    }

    private void refreshButton() {
        if (dataInstalled() && !eminenceInstalled()) {
            playButton.setText("BAIXAR ARQUIVOS DO EMINENCE E JOGAR");
            status.setText("Faltam os arquivos do Eminence (itens, interface e nomes dos servidores).");
            progress.setProgress(0);
        } else if (dataInstalled()) {
            playButton.setText("JOGAR");
            status.setText("Arquivos do jogo instalados.");
            progress.setProgress(1000);
        } else {
            playButton.setText("BAIXAR ARQUIVOS E JOGAR");
            status.setText("Na primeira vez o jogo baixa os arquivos (~800 MB). Use Wi-Fi.");
        }
    }

    private void onPlay() {
        if (busy) {
            return;
        }
        String host = hostField.getText().toString().trim();
        String port = portField.getText().toString().trim();
        if (host.isEmpty() || port.isEmpty()) {
            status.setText("Preencha o endereço e a porta do servidor.");
            return;
        }
        getSharedPreferences("eminence", MODE_PRIVATE).edit().putString("host", host).putString("port", port).apply();

        if (dataInstalled() && eminenceInstalled() && itemsRestored() && soundsInstalled()) {
            startGame(host, port);
            return;
        }

        busy = true;
        playButton.setEnabled(false);
        new Thread(() -> {
            try {
                if (!dataInstalled()) {
                    File zip = download(DATA_URL, "MU-Eminence-Data.zip", "Baixando arquivos do jogo");
                    install(zip, "", "Instalando");
                    writeMarker(DATA_MARKER, zip.length());
                    //noinspection ResultOfMethodCallIgnored
                    zip.delete();
                }
                if (!eminenceInstalled()) {
                    installEminencePackage();
                } else if (!itemsRestored()) {
                    try {
                        restoreItemTables();
                    } catch (IOException later) {
                        // file server down: play with what is installed, try again next start
                        android.util.Log.w("MUEminence", "item tables", later);
                    }
                }
                if (!soundsInstalled()) {
                    try {
                        File zip = download(SOUNDS_URL, "Sons.zip", "Baixando sons e músicas");
                        install(zip, "Data/", "Instalando sons");
                        writeMarker(SOUNDS_MARKER, zip.length());
                        //noinspection ResultOfMethodCallIgnored
                        zip.delete();
                    } catch (IOException noSounds) {
                        // sounds are optional: play without them, try again next time
                        soundsTriedThisRun = true;
                    }
                }
                ui.post(() -> {
                    busy = false;
                    playButton.setEnabled(true);
                    refreshButton();
                    startGame(host, port);
                });
            } catch (Exception error) {
                ui.post(() -> {
                    busy = false;
                    playButton.setEnabled(true);
                    playButton.setText("TENTAR DE NOVO");
                    status.setText("Falha: " + error.getMessage() + "\nO download continua de onde parou.");
                });
            }
        }, "eminence-download").start();
    }

    private void show(String text, long done, long total) {
        int value = total > 0 ? (int) Math.min(1000, done * 1000 / total) : 0;
        ui.post(() -> {
            status.setText(text);
            progress.setProgress(value);
        });
    }

    /** Downloads the data package, resuming a partial download when possible. */
    /** Eminence's own files: GitHub first, then the PC on the home Wi-Fi. Missing is not fatal. */
    private void installEminencePackage() throws IOException {
        String pc = getSharedPreferences("eminence", MODE_PRIVATE).getString("pc", DEFAULT_PC);
        String[] sources = {EMINENCE_URL, "http://" + pc + ":8766/Data.zip"};
        IOException last = null;
        for (String source : sources) {
            File zip;
            try {
                zip = download(source, "Eminence-Data.zip", "Baixando arquivos do Eminence");
            } catch (IOException error) {
                last = error;
                continue;
            }
            install(zip, "Data/", "Instalando Eminence");
            writeMarker(EMINENCE_MARKER, zip.length());
            writeMarker(ITEMS_MARKER, zip.length());
            //noinspection ResultOfMethodCallIgnored
            zip.delete();
            return;
        }
        // Play with the base files; the button offers the Eminence files again next time.
        show("Arquivos do Eminence indisponíveis agora (" + (last != null ? last.getMessage() : "?")
                + "). O jogo abre com os arquivos base.", 1, 1);
    }

    private boolean itemsRestored() {
        return new File(gameDir(), ITEMS_MARKER).exists();
    }

    /** Puts back the item tables that versions up to 1.4.0 replaced with an old copy (a few KB). */
    private void restoreItemTables() throws IOException {
        show("Atualizando a lista de itens (sets do Zodíaco)...", 0, 1);
        try {
            ItemTables.restore(EMINENCE_URL, new File(gameDir(), "Data/Items"));
            writeMarker(ITEMS_MARKER, 0);
        } catch (ItemTables.NoRangeException whole) {
            installEminencePackage();
        }
    }

    /** Items that came with the app and that the downloaded tables may not have yet. */
    private void addExtraItems() {
        for (String table : ItemTables.TABLES) {
            for (String name : new String[]{table, "Models/" + table}) {
                try (InputStream in = getAssets().open("itens-extra/" + name)) {
                    ItemTables.addMissing(new File(gameDir(), "Data/Items/" + name), readAll(in));
                } catch (IOException error) {
                    android.util.Log.w("MUEminence", "itens-extra/" + name, error);
                }
            }
        }
    }

    private void writeMarker(String name, long size) throws IOException {
        try (Writer marker = new OutputStreamWriter(new FileOutputStream(new File(gameDir(), name)), StandardCharsets.UTF_8)) {
            marker.write("size=" + size + "\n");
        }
    }

    private File download(String url, String fileName, String label) throws IOException {
        File part = new File(gameDir(), fileName + ".part");
        File zip = new File(gameDir(), fileName);
        if (zip.exists()) {
            return zip;
        }

        long have = part.exists() ? part.length() : 0;
        HttpURLConnection connection = (HttpURLConnection) new URL(url).openConnection();
        connection.setInstanceFollowRedirects(true);
        connection.setConnectTimeout(url.startsWith("http://") ? 6000 : 20000);
        connection.setReadTimeout(60000);
        if (have > 0) {
            connection.setRequestProperty("Range", "bytes=" + have + "-");
        }
        int code = connection.getResponseCode();
        if (code != 200 && code != 206) {
            throw new IOException("servidor de arquivos respondeu " + code);
        }
        boolean resumed = code == 206;
        if (!resumed) {
            have = 0;
        }
        long total = connection.getContentLengthLong();
        if (total > 0) {
            total += have;
        }

        try (InputStream in = new BufferedInputStream(connection.getInputStream());
             OutputStream out = new FileOutputStream(part, resumed)) {
            byte[] buffer = new byte[1 << 16];
            long done = have;
            long lastUpdate = 0;
            int read;
            while ((read = in.read(buffer)) > 0) {
                out.write(buffer, 0, read);
                done += read;
                long now = System.currentTimeMillis();
                if (now - lastUpdate > 250) {
                    lastUpdate = now;
                    show(String.format("%s: %d de %d MB", label,
                            done >> 20, Math.max(total, done) >> 20), done, total);
                }
            }
        } finally {
            connection.disconnect();
        }

        if (!part.renameTo(zip)) {
            throw new IOException("não consegui finalizar o arquivo baixado");
        }
        return zip;
    }

    /** Extracts the package into the game folder (Data/, fonts/, config.ini.template). */
    /** Extracts a package into the game folder, under {@code into} ("" or "Data/"). */
    private void install(File zip, String into, String label) throws IOException {
        File root = gameDir();
        String rootPath = root.getCanonicalPath() + File.separator;
        long total = zip.length();
        byte[] buffer = new byte[1 << 16];

        try (CountingInputStream counter = new CountingInputStream(new FileInputStream(zip));
             ZipInputStream in = new ZipInputStream(new BufferedInputStream(counter, 1 << 16))) {
            ZipEntry entry;
            long lastUpdate = 0;
            while ((entry = in.getNextEntry()) != null) {
                String name = entry.getName().replace('\\', '/');
                if (!into.isEmpty() && name.regionMatches(true, 0, into, 0, into.length())) {
                    name = name.substring(into.length()); // the package already has the Data/ prefix
                }
                name = into + name;
                File target = new File(root, name);
                if (!target.getCanonicalPath().startsWith(rootPath)) {
                    continue; // never write outside the game folder
                }
                if (entry.isDirectory()) {
                    target.mkdirs();
                    continue;
                }
                File parent = target.getParentFile();
                if (parent != null) {
                    parent.mkdirs();
                }
                try (OutputStream out = new FileOutputStream(target)) {
                    int read;
                    while ((read = in.read(buffer)) > 0) {
                        out.write(buffer, 0, read);
                    }
                }
                long now = System.currentTimeMillis();
                if (now - lastUpdate > 250) {
                    lastUpdate = now;
                    show(label + ": " + name, counter.count, total);
                }
            }
        }

        show("Arquivos instalados!", 1, 1);
    }

    /** Writes the server address into config.ini (created from the template the first time). */
    private void writeConfig(String host, String port) throws IOException {
        File root = gameDir();
        File config = new File(root, "config.ini");
        List<String> lines = new ArrayList<>();
        boolean fresh = !config.exists();
        File source = fresh ? new File(root, "config.ini.template") : config;
        if (source.exists()) {
            try (BufferedReader reader = new BufferedReader(new InputStreamReader(new FileInputStream(source), StandardCharsets.UTF_8))) {
                for (String line; (line = reader.readLine()) != null; ) {
                    lines.add(line);
                }
            }
        }

        String[][] presets = {
                // Alto
                {"60", "8", "1", "1", "1", "0", "0", "0"},
                // Médio
                {"45", "4", "1", "1", "0", "1", "0", "0"},
                // Leve
                {"30", "0", "0", "0", "0", "1", "1", "1"},
        };
        // The presets only go in on the first install or when picked on this screen; after that the
        // game's own options window (MENU > OPÇÕES) owns these values and they are kept.
        if (fresh || graphicsPicked) {
            String[] preset = presets[Math.max(0, Math.min(2, graphics))];
            setValue(lines, "Render", "FpsCap", preset[0]);
            setValue(lines, "Render", "Anisotropy", preset[1]);
            setValue(lines, "Render", "EnhancedLighting", preset[2]);
            setValue(lines, "Render", "DynamicLights", preset[3]);
            setValue(lines, "Render", "PostProcessing", preset[4]);
            setValue(lines, "Render", "DisableBoids", preset[5]);
            setValue(lines, "Render", "DisableWingShadow", preset[6]);
            setValue(lines, "Render", "DisableBodyShadows", preset[7]);
        }
        setValue(lines, "Render", "Antialiasing", "0"); // MSAA crashed Mali GPUs

        setValue(lines, "CONNECTION SETTINGS", "ServerIP", host);
        setValue(lines, "CONNECTION SETTINGS", "ServerPort", port);
        android.content.SharedPreferences prefs = getSharedPreferences("eminence", MODE_PRIVATE);
        if (fresh || !prefs.getBoolean("uiScale125", false)) {
            // Phone screens are small: the game's own interface (bars, EXP, inventory) a size up.
            setValue(lines, "UI", "UIScalePercent", "125");
            prefs.edit().putBoolean("uiScale125", true).apply();
        }
        if (fresh) {
            // Phone defaults: full screen, and no MSAA (it crashed Mali GPUs in the earlier test build).
            setValue(lines, "Window", "Windowed", "0");
            setValue(lines, "Render", "Antialiasing", "0");
            setValue(lines, "Render", "VSync", "1");
            setValue(lines, "UI", "Locale", "pt");
        }

        try (Writer out = new OutputStreamWriter(new FileOutputStream(config), StandardCharsets.UTF_8)) {
            for (String line : lines) {
                out.write(line);
                out.write("\n");
            }
        }
    }

    private static void setValue(List<String> lines, String section, String key, String value) {
        String header = "[" + section + "]";
        int sectionAt = -1;
        for (int i = 0; i < lines.size(); i++) {
            String line = lines.get(i).trim();
            if (line.equalsIgnoreCase(header)) {
                sectionAt = i;
                continue;
            }
            if (sectionAt >= 0) {
                if (line.startsWith("[")) {
                    lines.add(i, key + "=" + value);
                    return;
                }
                if (line.toLowerCase().startsWith(key.toLowerCase() + "=")) {
                    lines.set(i, key + "=" + value);
                    return;
                }
            }
        }
        if (sectionAt < 0) {
            lines.add(header);
        }
        lines.add(key + "=" + value);
    }

    private void startGame(String host, String port) {
        try {
            writeConfig(host, port);
        } catch (IOException error) {
            status.setText("Não consegui gravar config.ini: " + error.getMessage());
            return;
        }
        copyBundledData("dados", gameDir());
        addExtraItems();
        startActivity(new Intent(this, GameActivity.class));
        finish();
    }

    /** Files that ship inside the app (assets/dados) go over the game folder, so small art can
     *  arrive with an app update without a new data package. */
    private void copyBundledData(String assetPath, File target) {
        try {
            String[] children = getAssets().list(assetPath);
            if (children == null || children.length == 0) {
                try (InputStream in = getAssets().open(assetPath)) {
                    byte[] data = readAll(in);
                    if (target.isFile() && target.length() == data.length) {
                        return;
                    }
                    File parent = target.getParentFile();
                    if (parent != null) {
                        parent.mkdirs();
                    }
                    try (OutputStream out = new FileOutputStream(target)) {
                        out.write(data);
                    }
                }
                return;
            }
            for (String child : children) {
                copyBundledData(assetPath + "/" + child, new File(target, child));
            }
        } catch (IOException ignored) {
            // the game still runs without the extra art
        }
    }

    private static byte[] readAll(InputStream in) throws IOException {
        java.io.ByteArrayOutputStream buffer = new java.io.ByteArrayOutputStream();
        byte[] chunk = new byte[64 * 1024];
        int read;
        while ((read = in.read(chunk)) > 0) {
            buffer.write(chunk, 0, read);
        }
        return buffer.toByteArray();
    }

    /** Counts the compressed bytes read, for the install progress bar. */
    private static final class CountingInputStream extends java.io.FilterInputStream {
        long count;

        CountingInputStream(InputStream in) {
            super(in);
        }

        @Override
        public int read() throws IOException {
            int value = super.read();
            if (value >= 0) {
                count++;
            }
            return value;
        }

        @Override
        public int read(byte[] b, int off, int len) throws IOException {
            int read = super.read(b, off, len);
            if (read > 0) {
                count += read;
            }
            return read;
        }
    }
}
