package com.eminence.mumobile;

import android.content.Context;
import android.graphics.Bitmap;
import android.graphics.BitmapFactory;
import android.graphics.Canvas;
import android.graphics.Color;
import android.graphics.Paint;
import android.graphics.RectF;
import android.graphics.drawable.GradientDrawable;
import android.os.Bundle;
import android.os.Handler;
import android.os.Looper;
import android.view.Gravity;
import android.view.HapticFeedbackConstants;
import android.view.KeyEvent;
import android.view.MotionEvent;
import android.view.View;
import android.content.SharedPreferences;
import android.view.ViewGroup;
import android.widget.FrameLayout;
import android.widget.LinearLayout;
import android.widget.TextView;
import android.widget.Toast;

import org.libsdl.app.SDLActivity;
import org.libsdl.app.SDLSurface;

import java.io.InputStream;

/**
 * The game (the PC client in libmain.so) with a mobile control layer on top.
 *
 * - Joystick (bottom left): walks the character (holds the left mouse button on the ground in
 *   the stick's direction, as when holding the click on the PC).
 * - Tap on the game: left click, as on the PC (attack, talk, pick up, windows).
 * - Skills 1-5 around ATK (bottom right): tap = choose that skill and cast it on the last thing you
 *   touched; long press = put the skill under your finger in the skill list on that number
 *   (Ctrl+number on the PC). ATK: cast the current skill on the last thing you touched; hold to repeat.
 * - HELPER (MU Helper on/off, Home), CONFIG (MU Helper window, Z), AUTO POT (Shift+Q), potions Q W E R,
 *   and C, V, M, MAPA (Tab), ENTER, ESC.
 */
public class GameActivity extends SDLActivity {

    private static final Handler UI = new Handler(Looper.getMainLooper());
    private static final int GOLD = Color.rgb(240, 214, 150);

    /** Last place a finger touched the game, in window pixels: where skills are aimed. */
    static volatile float lastX = -1f;
    static volatile float lastY = -1f;

    private boolean helperOn;
    private boolean autoPotOn;
    private boolean itemsOn;
    private static final int FILL_OFF = Color.argb(45, 20, 16, 12);
    /** PvP mode: skills aim at the nearest player, with Ctrl held (forced attack, as on the PC). */
    static volatile boolean pvpMode;

    /** Game state read from libmain.so (App/Platform/Android/AndroidBridge.cpp). */
    private static native int nativeScene();
    private static native boolean nativeBigWindowOpen();
    private static native float[] nativeAim();
    private static native void nativeSetAttack(int mode);
    private static native void nativeAttackOnce(int mode);
    private static native void nativeToggleSkillList();
    private static native void nativeAssignSkill(int slot);
    private static native boolean nativeSkillGridOpen();
    private static native boolean nativeHelperActive();
    private static native void nativeOpenOptions();
    private static native int[] nativeSlotIcons();
    private final TextView[] skillViews = new TextView[5];
    private final String[] skillIconKeys = new String[5];
    private final android.graphics.Bitmap[] atlases = new android.graphics.Bitmap[6];
    private static native void nativeChatCommand(String command);
    private View helperIcon;
    private TextView helperLabel;
    private static final float ICON_ON = 0.95f;
    private static final float ICON_OFF = 0.7f;

    private static int attackMode() {
        return pvpMode ? 2 : 1;
    }

    private static void setAttack(int mode) {
        try {
            nativeSetAttack(mode);
        } catch (Throwable ignored) {
            // game library not ready
        }
    }

    private static void attackOnce() {
        try {
            nativeAttackOnce(attackMode());
        } catch (Throwable ignored) {
            // game library not ready
        }
    }

    private static final int MAIN_SCENE = 5;
    private View gameControls;
    private View menuControls;
    private final Runnable poll = new Runnable() {
        @Override
        public void run() {
            int scene = -1;
            boolean big = false;
            try {
                scene = nativeScene();
                big = nativeBigWindowOpen();
                refreshSkillIcons();
                boolean on = nativeHelperActive();
                if (helperIcon != null && on != helperOn) {
                    helperOn = on;
                    paintIcon(helperIcon, helperLabel, "HELPER", helperOn);
                }
            } catch (Throwable ignored) {
                // game library not ready yet
            }
            boolean playing = scene == MAIN_SCENE && !big;
            if (!playing) {
                setAttack(0);
            }
            if (gameControls != null) {
                gameControls.setVisibility(playing ? View.VISIBLE : View.GONE);
            }
            if (menuControls != null) {
                menuControls.setVisibility(playing ? View.GONE : View.VISIBLE);
            }
            UI.postDelayed(this, 250);
        }
    };

    /** Where skills go: the nearest monster, else the hero (self skills), else the last touch. */
    private static float[] aimPoint() {
        try {
            float[] aim = nativeAim();
            if (pvpMode && aim != null && aim.length >= 6 && aim[4] >= 0) {
                return new float[]{aim[4], aim[5]};
            }
            if (aim != null && aim[0] >= 0) {
                return new float[]{aim[0], aim[1]};
            }
            if (aim != null && aim[2] >= 0) {
                return new float[]{aim[2], aim[3]};
            }
        } catch (Throwable ignored) {
            // fall back to the last touch
        }
        return lastX >= 0 ? new float[]{lastX, lastY} : null;
    }

    /** Presses a key for a moment. Called from the game (JNI) for the phone keyboard's Enter. */
    public static void pressKey(int keyCode) {
        UI.post(() -> {
            SDLActivity.onNativeKeyDown(keyCode);
            UI.postDelayed(() -> SDLActivity.onNativeKeyUp(keyCode), 90);
        });
    }

    @Override
    protected SDLSurface createSDLSurface(Context context) {
        return new GameSurface(context);
    }

    @Override
    protected void onCreate(Bundle savedInstanceState) {
        applyLightProfileIfWeak();
        super.onCreate(savedInstanceState);
        if (mLayout != null) {
            mLayout.addView(buildOverlay(), new ViewGroup.LayoutParams(
                    ViewGroup.LayoutParams.MATCH_PARENT, ViewGroup.LayoutParams.MATCH_PARENT));
            UI.postDelayed(poll, 500);
            // After 2 minutes of play, send the game's log to the server (painel > Erros dos
            // jogadores), as the PC launcher does: graphics mode, sounds, errors.
            UI.postDelayed(() -> sendReport("relatorio automatico do celular (2 min de jogo)"), 120_000);
        }
    }

    // Eminence: modo leve automatico so para celular fraco (pouca RAM ou poucos nucleos). Roda uma
    // vez, antes do jogo ler o config.ini; celular bom fica com o grafico de sempre. Depois o
    // jogador ainda pode mudar tudo nas opcoes do jogo, que a gente nao mexe mais.
    private static final int LIGHT_PROFILE_VERSION = 1;

    static boolean isWeakDevice(Context context) {
        try {
            android.app.ActivityManager am = (android.app.ActivityManager) context.getSystemService(Context.ACTIVITY_SERVICE);
            if (am != null) {
                if (am.isLowRamDevice()) {
                    return true;
                }
                android.app.ActivityManager.MemoryInfo info = new android.app.ActivityManager.MemoryInfo();
                am.getMemoryInfo(info);
                if (info.totalMem > 0 && info.totalMem < 3_500L * 1024 * 1024) {
                    return true;
                }
            }
        } catch (Exception ignored) {
            // segue para o teste dos nucleos
        }
        return Runtime.getRuntime().availableProcessors() <= 4;
    }

    private void applyLightProfileIfWeak() {
        try {
            SharedPreferences prefs = getSharedPreferences("eminence", MODE_PRIVATE);
            if (prefs.getInt("perfilLeve", 0) >= LIGHT_PROFILE_VERSION) {
                return;
            }
            boolean weak = isWeakDevice(this);
            // Quem ja escolheu o grafico na tela inicial (Alto/Medio/Leve) fica com a escolha dele.
            boolean chosen = prefs.contains("graphics");
            SharedPreferences.Editor edit = prefs.edit().putInt("perfilLeve", LIGHT_PROFILE_VERSION).putBoolean("celularFraco", weak);
            if (weak && !chosen) {
                edit.putInt("graphics", 2);
            }
            edit.apply();
            if (!weak || chosen) {
                return;
            }
            java.io.File dir = getExternalFilesDir(null) != null ? getExternalFilesDir(null) : getFilesDir();
            java.util.LinkedHashMap<String, String> render = new java.util.LinkedHashMap<>();
            render.put("FpsCap", "30");
            render.put("DisableBoids", "1");
            render.put("DisableWingShadow", "1");
            render.put("DisableBodyShadows", "1");
            render.put("DynamicLights", "0");
            render.put("EnhancedLighting", "0");
            render.put("PostProcessing", "0");
            render.put("Anisotropy", "0");
            render.put("Antialiasing", "0");
            setIniValues(new java.io.File(dir, "config.ini"), "Render", render);
        } catch (Exception ignored) {
            // sem modo leve: o jogo abre com o grafico normal
        }
    }

    private static void setIniValues(java.io.File file, String section, java.util.Map<String, String> values) throws java.io.IOException {
        java.util.List<String> lines = new java.util.ArrayList<>();
        if (file.exists()) {
            lines.addAll(java.nio.file.Files.readAllLines(file.toPath(), java.nio.charset.StandardCharsets.UTF_8));
        }
        java.util.Map<String, String> pending = new java.util.LinkedHashMap<>(values);
        int sectionStart = -1;
        int sectionEnd = lines.size();
        for (int i = 0; i < lines.size(); i++) {
            String t = lines.get(i).trim();
            if (t.startsWith("[") && t.endsWith("]")) {
                if (sectionStart >= 0) {
                    sectionEnd = i;
                    break;
                }
                if (t.substring(1, t.length() - 1).trim().equalsIgnoreCase(section)) {
                    sectionStart = i;
                }
            }
        }
        if (sectionStart < 0) {
            if (!lines.isEmpty() && !lines.get(lines.size() - 1).trim().isEmpty()) {
                lines.add("");
            }
            lines.add("[" + section + "]");
            sectionStart = lines.size() - 1;
            sectionEnd = lines.size();
        } else {
            for (int i = sectionStart + 1; i < sectionEnd; i++) {
                String line = lines.get(i);
                int eq = line.indexOf('=');
                if (eq <= 0) {
                    continue;
                }
                String key = line.substring(0, eq).trim();
                for (java.util.Map.Entry<String, String> e : values.entrySet()) {
                    if (e.getKey().equalsIgnoreCase(key)) {
                        lines.set(i, e.getKey() + "=" + e.getValue());
                        pending.remove(e.getKey());
                    }
                }
            }
        }
        int insertAt = sectionEnd;
        while (insertAt > sectionStart + 1 && lines.get(insertAt - 1).trim().isEmpty()) {
            insertAt--;
        }
        for (java.util.Map.Entry<String, String> e : pending.entrySet()) {
            lines.add(insertAt++, e.getKey() + "=" + e.getValue());
        }
        java.io.File parent = file.getParentFile();
        if (parent != null) {
            parent.mkdirs();
        }
        java.nio.file.Files.write(file.toPath(), lines, java.nio.charset.StandardCharsets.UTF_8);
    }

    private static boolean reportSent;

    private void sendReport(String reason) {
        if (reportSent) {
            return;
        }
        reportSent = true;
        final java.io.File dir = getExternalFilesDir(null) != null ? getExternalFilesDir(null) : getFilesDir();
        final String model = android.os.Build.MANUFACTURER + " " + android.os.Build.MODEL;
        final String osVersion = android.os.Build.VERSION.RELEASE + " (API " + android.os.Build.VERSION.SDK_INT + ")";
        String version = "?";
        try {
            version = getPackageManager().getPackageInfo(getPackageName(), 0).versionName;
        } catch (Exception ignored) {
            // keep "?"
        }
        final String appVersion = version;
        new Thread(() -> {
            try {
                StringBuilder sb = new StringBuilder();
                sb.append("Motivo: ").append(reason).append('\n');
                sb.append("Celular: ").append(model).append(" | Android ").append(osVersion).append('\n');
                sb.append("App: ").append(appVersion).append('\n');
                java.io.File config = new java.io.File(dir, "config.ini");
                if (config.exists()) {
                    sb.append("\n---- config.ini ----\n");
                    for (String line : java.nio.file.Files.readAllLines(config.toPath())) {
                        if (!line.toLowerCase().contains("pass")) {
                            sb.append(line).append('\n');
                        }
                    }
                }
                java.io.File log = new java.io.File(dir, "MuError.log");
                sb.append("\n---- MuError.log ----\n");
                if (log.exists()) {
                    java.util.List<String> lines = java.nio.file.Files.readAllLines(log.toPath(),
                            java.nio.charset.StandardCharsets.ISO_8859_1);
                    int from = Math.max(0, lines.size() - 600);
                    for (int i = from; i < lines.size(); i++) {
                        sb.append(lines.get(i)).append('\n');
                    }
                } else {
                    sb.append("(sem MuError.log)\n");
                }
                byte[] data = sb.toString().getBytes(java.nio.charset.StandardCharsets.UTF_8);
                for (String url : new String[]{"http://179.199.147.193:8097/api/erro-jogo",
                        "https://www.mueminence.com.br/api/erro-jogo"}) {
                    try {
                        java.net.HttpURLConnection c = (java.net.HttpURLConnection) new java.net.URL(url).openConnection();
                        c.setRequestMethod("POST");
                        c.setDoOutput(true);
                        c.setConnectTimeout(8000);
                        c.setReadTimeout(8000);
                        c.setRequestProperty("Content-Type", "text/plain; charset=utf-8");
                        c.getOutputStream().write(data);
                        int code = c.getResponseCode();
                        c.disconnect();
                        if (code >= 200 && code < 300) {
                            return;
                        }
                    } catch (Exception ignored) {
                        // try the next address
                    }
                }
            } catch (Exception ignored) {
                // reports are best effort
            }
        }, "eminence-report").start();
    }

    /**
     * The phone keyboard's Enter (the green arrow key) sends its press and release at the same
     * instant, too fast for the game to notice. Turn it into a real, short press.
     */
    @Override
    public boolean dispatchKeyEvent(KeyEvent event) {
        int code = event.getKeyCode();
        if (code == KeyEvent.KEYCODE_ENTER || code == KeyEvent.KEYCODE_NUMPAD_ENTER) {
            if (event.getAction() == KeyEvent.ACTION_DOWN && event.getRepeatCount() == 0) {
                pressKey(KeyEvent.KEYCODE_ENTER);
            }
            return true;
        }
        return super.dispatchKeyEvent(event);
    }

    @Override
    protected void onDestroy() {
        UI.removeCallbacks(poll);
        super.onDestroy();
    }

    private int dp(float value) {
        return Math.round(value * getResources().getDisplayMetrics().density);
    }

    // ---------------------------------------------------------------- layout

    private View buildOverlay() {
        FrameLayout overlay = new FrameLayout(this);
        overlay.setClickable(false);

        // Outside the game world (login, character choice) or with a big window open (inventory,
        // MU Helper...): only Tab / Enter / Esc, small, out of the way.
        // At the top, so the phone keyboard never covers them.
        LinearLayout menu = row();
        menu.addView(keyButton("TAB", KeyEvent.KEYCODE_TAB, 58, 38));
        menu.addView(keyButton("ENTER", KeyEvent.KEYCODE_ENTER, 64, 38));
        menu.addView(keyButton("ESC", KeyEvent.KEYCODE_ESCAPE, 52, 38));
        overlay.addView(menu, at(Gravity.TOP | Gravity.START, 6, 34, 0, 0));
        menuControls = menu;
        menu.setVisibility(View.GONE);

        FrameLayout game = new FrameLayout(this);
        overlay.addView(game, new FrameLayout.LayoutParams(
                ViewGroup.LayoutParams.MATCH_PARENT, ViewGroup.LayoutParams.MATCH_PARENT));
        gameControls = game;
        game.setVisibility(View.GONE);

        // Invisible joystick: anywhere on the lower left; it appears under the thumb.
        Joystick stick = new Joystick(this);
        FrameLayout.LayoutParams zone = new FrameLayout.LayoutParams(
                ViewGroup.LayoutParams.MATCH_PARENT, ViewGroup.LayoutParams.MATCH_PARENT);
        game.addView(stick, zone);
        stick.post(() -> {
            View root = (View) stick.getParent();
            FrameLayout.LayoutParams p = new FrameLayout.LayoutParams(
                    Math.round(root.getWidth() * 0.38f), Math.round(root.getHeight() * 0.66f),
                    Gravity.BOTTOM | Gravity.START);
            stick.setLayoutParams(p);
        });

        // Top right, always: ITENS (names of what is on the ground, Alt), AUTO POT, HELPER and the
        // MENU button that opens everything else. Kept small and see-through.
        LinearLayout top = row();
        top.setGravity(Gravity.TOP);
        TextView[] itemsStatus = {null};
        View items = iconToggle("ui/hud_itens.png", "ITENS", itemsStatus);
        items.setOnClickListener(v -> {
            tapKeys(new int[]{KeyEvent.KEYCODE_ALT_LEFT});
            itemsOn = !itemsOn;
            paintIcon(v, itemsStatus[0], "ITENS", itemsOn);
        });
        TextView[] potStatus = {null};
        View pot = iconToggle("ui/hud_pocao.png", "AUTO POT", potStatus);
        pot.setOnClickListener(v -> {
            tapKeys(new int[]{KeyEvent.KEYCODE_SHIFT_LEFT, KeyEvent.KEYCODE_Q});
            autoPotOn = !autoPotOn;
            paintIcon(v, potStatus[0], "AUTO POT", autoPotOn);
        });
        TextView[] helperStatus = {null};
        View helper = iconToggle("ui/hud_helper.png", "HELPER", helperStatus);
        helperIcon = helper;
        helperLabel = helperStatus[0];
        helper.setOnClickListener(v -> {
            // the poll paints ON/OFF from the game's real helper state
            tapKeys(new int[]{KeyEvent.KEYCODE_MOVE_HOME});
        });
        TextView[] menuStatus = {null};
        View menuButton = iconToggle("ui/hud_menu.png", "MENU", menuStatus);
        menuButton.setAlpha(ICON_ON);
        top.addView(items);
        top.addView(pot);
        top.addView(helper);
        top.addView(menuButton);
        game.addView(top, at(Gravity.TOP | Gravity.END, 0, 4, 6, 0));

        // The MENU panel: one solid card with tabs, six big buttons per tab, instead of every
        // button floating over the game at once. Closed by default; remembers the last tab.
        LinearLayout panel = new LinearLayout(this);
        panel.setOrientation(LinearLayout.VERTICAL);
        panel.setPadding(dp(8), dp(6), dp(8), dp(8));
        GradientDrawable card = new GradientDrawable();
        card.setColor(Color.argb(232, 18, 11, 8));
        card.setStroke(dp(1.5f), Color.argb(200, 214, 168, 74));
        card.setCornerRadius(dp(12));
        panel.setBackground(card);
        panel.setClickable(true); // taps on the card never reach the game below

        TextView pvp = menuCell("PVP\nOFF");
        pvp.setOnClickListener(v -> {
            pvpMode = !pvpMode;
            ((TextView) v).setText(pvpMode ? "PVP\nLIGADO" : "PVP\nOFF");
            ((GradientDrawable) v.getBackground()).setColor(pvpMode ? Color.argb(235, 30, 110, 40) : CELL_FILL);
            v.performHapticFeedback(HapticFeedbackConstants.KEYBOARD_TAP);
            Toast.makeText(this, pvpMode
                    ? "PVP: ATK e skills atacam o jogador mais perto"
                    : "PVP desligado: ATK e skills atacam monstros", Toast.LENGTH_SHORT).show();
        });
        TextView config = menuCell("CONFIG\nHELPER");
        config.setOnClickListener(v -> tapKeys(new int[]{KeyEvent.KEYCODE_Z}));
        TextView options = menuCell("OPÇÕES\nGRÁFICO");
        options.setOnClickListener(v -> {
            try {
                nativeOpenOptions(); // the game's own window: quality, FPS, interface size
            } catch (Throwable ignored) {
                // game library not ready
            }
        });
        // SAIR: o celular nao tem tecla ESC; pergunta se quer o menu do jogo (trocar personagem /
        // servidor) ou fechar o app de vez.
        TextView sair = menuCell("SAIR DO\nJOGO");
        ((GradientDrawable) sair.getBackground()).setColor(Color.argb(235, 110, 24, 18));
        sair.setOnClickListener(v -> {
            v.performHapticFeedback(HapticFeedbackConstants.KEYBOARD_TAP);
            new android.app.AlertDialog.Builder(this)
                    .setTitle("Sair do MU Eminence")
                    .setMessage("Trocar de personagem/servidor ou fechar o jogo?")
                    .setPositiveButton("FECHAR O JOGO", (d, w) -> {
                        finishAndRemoveTask();
                        android.os.Process.killProcess(android.os.Process.myPid());
                    })
                    .setNeutralButton("TROCAR PERSONAGEM", (d, w) -> tapKeys(new int[]{KeyEvent.KEYCODE_ESCAPE}))
                    .setNegativeButton("CANCELAR", null)
                    .show();
        });
        View[][] tabs = {
                {menuKey("PERSONAGEM", KeyEvent.KEYCODE_C), menuKey("INVENTÁRIO", KeyEvent.KEYCODE_V),
                        menuKey("MAPA", KeyEvent.KEYCODE_TAB), options, config, pvp, sair},
                {menuKey("INVASÕES\nEVENTOS", KeyEvent.KEYCODE_N), menuKey("BANCO\nJOIAS", KeyEvent.KEYCODE_J), menuCommand("BAÚ", "/openware"),
                        menuCommand("RESET", "/reset"), menuCommand("EVOLUÇÃO", "/evo"),
                        menuCommand("PEGAR\nTICKETS", "/tickets pegar"), menuCommand("ARENA\nVIP", "/vip1"),
                        menuKey("ROLETA", KeyEvent.KEYCODE_Y)},
                {menuKey("MOVER", KeyEvent.KEYCODE_M), menuKey("PARTY", KeyEvent.KEYCODE_P),
                        menuKey("GUILD", KeyEvent.KEYCODE_G), menuKey("AMIGOS", KeyEvent.KEYCODE_F),
                        menuKey("COMANDOS", KeyEvent.KEYCODE_J), menuKey("JANELAS", KeyEvent.KEYCODE_U)},
                {menuKey("Q", KeyEvent.KEYCODE_Q), menuKey("W", KeyEvent.KEYCODE_W),
                        menuKey("E", KeyEvent.KEYCODE_E), menuKey("R", KeyEvent.KEYCODE_R),
                        menuKey("CHAT\n(ENTER)", KeyEvent.KEYCODE_ENTER), menuKey("FECHAR\nJANELA", KeyEvent.KEYCODE_ESCAPE)}};
        String[] tabNames = {"JOGO", "ATALHOS", "SOCIAL", "TECLAS"};
        LinearLayout tabRow = row();
        LinearLayout grid = new LinearLayout(this);
        grid.setOrientation(LinearLayout.VERTICAL);
        TextView[] tabViews = new TextView[tabNames.length];
        SharedPreferences menuPrefs = getSharedPreferences("eminence", MODE_PRIVATE);
        Runnable[] showTab = new Runnable[1];
        int[] currentTab = {Math.max(0, Math.min(tabNames.length - 1, menuPrefs.getInt("menuTab", 0)))};
        showTab[0] = () -> {
            grid.removeAllViews();
            View[] cells = tabs[currentTab[0]];
            for (int r = 0; r < cells.length; r += 3) {
                LinearLayout line = row();
                for (int c = r; c < Math.min(r + 3, cells.length); c++) {
                    if (cells[c].getParent() != null) {
                        ((ViewGroup) cells[c].getParent()).removeView(cells[c]);
                    }
                    line.addView(cells[c]);
                }
                grid.addView(line);
            }
            for (int i = 0; i < tabViews.length; i++) {
                boolean on = i == currentTab[0];
                tabViews[i].setTextColor(on ? Color.rgb(255, 230, 160) : Color.argb(150, 240, 214, 150));
                ((GradientDrawable) tabViews[i].getBackground()).setColor(
                        on ? Color.argb(255, 92, 26, 18) : Color.TRANSPARENT);
            }
            menuPrefs.edit().putInt("menuTab", currentTab[0]).apply();
        };
        for (int i = 0; i < tabNames.length; i++) {
            final int index = i;
            TextView tab = new TextView(this);
            tab.setText(tabNames[i]);
            tab.setGravity(Gravity.CENTER);
            tab.setTextSize(11.5f);
            tab.setTypeface(android.graphics.Typeface.DEFAULT_BOLD);
            tab.setLetterSpacing(0.06f);
            GradientDrawable tabBg = new GradientDrawable();
            tabBg.setCornerRadius(dp(7));
            tabBg.setStroke(dp(1), Color.argb(120, 214, 168, 74));
            tab.setBackground(tabBg);
            LinearLayout.LayoutParams tp = new LinearLayout.LayoutParams(dp(72), dp(30));
            tp.setMargins(dp(2), dp(2), dp(2), dp(6));
            tab.setLayoutParams(tp);
            tab.setOnClickListener(v -> {
                currentTab[0] = index;
                showTab[0].run();
                v.performHapticFeedback(HapticFeedbackConstants.KEYBOARD_TAP);
            });
            tabViews[i] = tab;
            tabRow.addView(tab);
        }
        panel.addView(tabRow);
        panel.addView(grid);
        showTab[0].run();
        panel.setVisibility(View.GONE);
        game.addView(panel, at(Gravity.TOP | Gravity.END, 0, 92, 10, 0));
        menuButton.setOnClickListener(v -> {
            boolean open = panel.getVisibility() != View.VISIBLE;
            panel.setVisibility(open ? View.VISIBLE : View.GONE);
            menuStatus[0].setText(open ? "FECHAR" : "MENU");
        });

        // Bottom right: ATK with the five skills around it.
        TextView atk = skillButton("", 0, 88);
        Bitmap atkArt = loadBitmap("ui/hud_atk.png");
        if (atkArt != null) {
            atk.setBackground(new android.graphics.drawable.BitmapDrawable(getResources(), atkArt));
            atk.setAlpha(0.9f);
        } else {
            atk.setText("ATK");
        }
        game.addView(atk, at(Gravity.BOTTOM | Gravity.END, 0, 0, 12, 18, 88, 88));
        TextView skills = pill("SKILLS", 62, 34, FILL_OFF);
        skills.setOnClickListener(v -> {
            try {
                nativeToggleSkillList();
            } catch (Throwable ignored) {
                // game library not ready
            }
        });
        game.addView(skills, at(Gravity.BOTTOM | Gravity.END, 0, 0, 20, 176, 62, 34));
        int[][] spots = { // right, bottom margins (dp) for skills 1..5
                {104, 20}, {94, 92}, {24, 112}, {172, 28}, {160, 100}};
        for (int i = 0; i < 5; i++) {
            TextView skill = skillButton("", i + 1, 54);
            skillViews[i] = skill;
            game.addView(skill, at(Gravity.BOTTOM | Gravity.END, 0, 0, spots[i][0], spots[i][1], 54, 54));
            // number tag: same spot on every slot (bottom centre), small and sharp, HUD gold
            TextView tag = new TextView(this);
            tag.setText(String.valueOf(i + 1));
            tag.setGravity(Gravity.CENTER);
            tag.setTextSize(11);
            tag.setTypeface(android.graphics.Typeface.DEFAULT_BOLD);
            tag.setTextColor(Color.rgb(246, 222, 160));
            GradientDrawable tagBg = new GradientDrawable();
            tagBg.setShape(GradientDrawable.OVAL);
            tagBg.setColor(Color.argb(230, 40, 10, 8));
            tagBg.setStroke(dp(1.2f), Color.rgb(214, 168, 74));
            tag.setBackground(tagBg);
            tag.setClickable(false);
            game.addView(tag, at(Gravity.BOTTOM | Gravity.END, 0, 0,
                    spots[i][0] + 18, spots[i][1] - 8, 18, 18));
        }
        return overlay;
    }

    private static final int CELL_FILL = Color.argb(235, 44, 28, 20);

    /** A MENU button: same size everywhere, solid, readable over any map. */
    private TextView menuCell(String text) {
        TextView view = new TextView(this);
        view.setText(text);
        view.setGravity(Gravity.CENTER);
        view.setTextColor(Color.rgb(240, 214, 150));
        view.setTextSize(text.length() <= 1 ? 17 : 11.5f);
        view.setTypeface(android.graphics.Typeface.DEFAULT_BOLD);
        GradientDrawable background = new GradientDrawable();
        background.setColor(CELL_FILL);
        background.setStroke(dp(1.2f), Color.argb(170, 214, 168, 74));
        background.setCornerRadius(dp(8));
        view.setBackground(background);
        LinearLayout.LayoutParams p = new LinearLayout.LayoutParams(dp(98), dp(44));
        p.setMargins(dp(3), dp(3), dp(3), dp(3));
        view.setLayoutParams(p);
        return view;
    }

    private TextView menuKey(String text, int keyCode) {
        TextView view = menuCell(text);
        view.setOnTouchListener((v, event) -> {
            switch (event.getActionMasked()) {
                case MotionEvent.ACTION_DOWN:
                    v.setAlpha(0.6f);
                    v.performHapticFeedback(HapticFeedbackConstants.KEYBOARD_TAP);
                    SDLActivity.onNativeKeyDown(keyCode);
                    return true;
                case MotionEvent.ACTION_UP:
                case MotionEvent.ACTION_CANCEL:
                    v.setAlpha(1f);
                    SDLActivity.onNativeKeyUp(keyCode);
                    return true;
                default:
                    return true;
            }
        });
        return view;
    }

    private TextView menuCommand(String text, String command) {
        TextView view = menuCell(text);
        view.setOnClickListener(v -> {
            try {
                nativeChatCommand(command);
                v.performHapticFeedback(HapticFeedbackConstants.KEYBOARD_TAP);
            } catch (Throwable ignored) {
                // game library not ready
            }
        });
        return view;
    }

    private LinearLayout row() {
        LinearLayout row = new LinearLayout(this);
        row.setOrientation(LinearLayout.HORIZONTAL);
        return row;
    }

    private FrameLayout.LayoutParams at(int gravity, int left, int top, int right, int bottom) {
        FrameLayout.LayoutParams p = new FrameLayout.LayoutParams(
                ViewGroup.LayoutParams.WRAP_CONTENT, ViewGroup.LayoutParams.WRAP_CONTENT, gravity);
        p.setMargins(dp(left), dp(top), dp(right), dp(bottom));
        return p;
    }

    private FrameLayout.LayoutParams at(int gravity, int left, int top, int right, int bottom, int w, int h) {
        FrameLayout.LayoutParams p = new FrameLayout.LayoutParams(dp(w), dp(h), gravity);
        p.setMargins(dp(left), dp(top), dp(right), dp(bottom));
        return p;
    }

    private TextView pill(String text, int widthDp, int heightDp, int fill) {
        TextView view = new TextView(this);
        view.setText(text);
        view.setGravity(Gravity.CENTER);
        view.setTextColor(Color.argb(210, 240, 214, 150));
        view.setTextSize(text.replace("\n", "").length() > 3 ? 11 : 16);
        view.setShadowLayer(3f, 0f, 1f, Color.BLACK);
        GradientDrawable background = new GradientDrawable();
        background.setColor(fill);
        background.setStroke(dp(1.2f), Color.argb(110, 210, 170, 90));
        background.setCornerRadius(dp(Math.min(widthDp, heightDp) / 2f));
        view.setBackground(background);
        LinearLayout.LayoutParams p = new LinearLayout.LayoutParams(dp(widthDp), dp(heightDp));
        p.setMargins(dp(3), dp(3), dp(3), dp(3));
        view.setLayoutParams(p);
        return view;
    }

    /** Game icon atlas (Data/Interface/*.OZJ = JPEG after a 24-byte header), loaded once. */
    private android.graphics.Bitmap atlas(int id) {
        if (id <= 0 || id >= atlases.length) {
            return null;
        }
        if (atlases[id] == null) {
            String[] names = {null, "newui_skill", "newui_skill2", "newui_skill3", "newui_command", "new_Master_Icon"};
            java.io.File dir = getExternalFilesDir(null) != null ? getExternalFilesDir(null) : getFilesDir();
            java.io.File file = new java.io.File(dir, "Data/Interface/" + names[id] + ".OZJ");
            if (!file.exists()) {
                file = new java.io.File(dir, "Data/Interface/" + names[id] + ".ozj");
            }
            try {
                byte[] data = java.nio.file.Files.readAllBytes(file.toPath());
                int skip = (data.length > 26 && (data[24] & 0xff) == 0xFF && (data[25] & 0xff) == 0xD8) ? 24 : 0;
                atlases[id] = BitmapFactory.decodeByteArray(data, skip, data.length - skip);
            } catch (Exception e) {
                return null;
            }
        }
        return atlases[id];
    }

    /** Puts the real skill icon (20x28 cell of the game's atlas) inside each gold ring 1..5. */
    private void refreshSkillIcons() {
        int[] icons = nativeSlotIcons();
        for (int i = 0; i < 5 && icons != null && icons.length >= 15; i++) {
            TextView view = skillViews[i];
            if (view == null) {
                continue;
            }
            String key = icons[i * 3] + ":" + icons[i * 3 + 1] + ":" + icons[i * 3 + 2];
            if (key.equals(skillIconKeys[i])) {
                continue;
            }
            skillIconKeys[i] = key;
            android.graphics.Bitmap sheet = atlas(icons[i * 3]);
            int size = dp(54);
            android.graphics.Bitmap out = android.graphics.Bitmap.createBitmap(size, size, android.graphics.Bitmap.Config.ARGB_8888);
            android.graphics.Canvas canvas = new android.graphics.Canvas(out);
            android.graphics.Paint paint = new android.graphics.Paint(android.graphics.Paint.ANTI_ALIAS_FLAG | android.graphics.Paint.FILTER_BITMAP_FLAG);
            float r = size / 2f;
            paint.setColor(Color.argb(110, 60, 10, 8));
            canvas.drawCircle(r, r, r - dp(1), paint);
            if (sheet != null) {
                int x = icons[i * 3 + 1] * 20;
                int y = icons[i * 3 + 2] * 28;
                if (x + 20 <= sheet.getWidth() && y + 28 <= sheet.getHeight()) {
                    android.graphics.Path clip = new android.graphics.Path();
                    clip.addCircle(r, r, r - dp(3), android.graphics.Path.Direction.CW);
                    canvas.save();
                    canvas.clipPath(clip);
                    // 20x28 cell: scale to cover the circle
                    float scale = (size - dp(4)) / 20f;
                    float w = 20 * scale, h = 28 * scale;
                    android.graphics.RectF dst = new android.graphics.RectF(r - w / 2, r - h / 2, r + w / 2, r + h / 2);
                    canvas.drawBitmap(sheet, new android.graphics.Rect(x, y, x + 20, y + 28), dst, paint);
                    canvas.restore();
                }
            }
            paint.setStyle(android.graphics.Paint.Style.STROKE);
            paint.setStrokeWidth(dp(1.6f));
            paint.setColor(Color.argb(220, 214, 168, 74));
            canvas.drawCircle(r, r, r - dp(1), paint);
            view.setBackground(new android.graphics.drawable.BitmapDrawable(getResources(), out));
        }
    }

    private Bitmap loadBitmap(String path) {
        try (InputStream in = getAssets().open(path)) {
            return BitmapFactory.decodeStream(in);
        } catch (Exception e) {
            return null;
        }
    }

    /** Round HUD icon (ChatGPT art) with a small status line under it. */
    private View iconToggle(String asset, String name, TextView[] statusOut) {
        LinearLayout box = new LinearLayout(this);
        box.setOrientation(LinearLayout.VERTICAL);
        box.setGravity(Gravity.CENTER_HORIZONTAL);
        View icon = new View(this);
        Bitmap art = loadBitmap(asset);
        if (art != null) {
            icon.setBackground(new android.graphics.drawable.BitmapDrawable(getResources(), art));
        }
        box.addView(icon, new LinearLayout.LayoutParams(dp(52), dp(52)));
        TextView status = new TextView(this);
        status.setText(name.equals("MENU") ? "MENU" : name + "\nOFF");
        status.setTextSize(10f);
        status.setLineSpacing(0f, 0.9f);
        status.setTypeface(android.graphics.Typeface.DEFAULT_BOLD);
        status.setGravity(Gravity.CENTER);
        status.setTextColor(Color.argb(220, 240, 214, 150));
        status.setShadowLayer(3f, 0f, 1f, Color.BLACK);
        status.setPadding(dp(4), 0, dp(4), 0);
        GradientDrawable chip = new GradientDrawable();
        chip.setColor(Color.argb(120, 10, 8, 6));
        chip.setCornerRadius(dp(6));
        status.setBackground(chip);
        LinearLayout.LayoutParams sp = new LinearLayout.LayoutParams(
                ViewGroup.LayoutParams.WRAP_CONTENT, ViewGroup.LayoutParams.WRAP_CONTENT);
        sp.topMargin = dp(1);
        box.addView(status, sp);
        LinearLayout.LayoutParams bp = new LinearLayout.LayoutParams(dp(70), ViewGroup.LayoutParams.WRAP_CONTENT);
        bp.setMargins(dp(1), dp(3), dp(1), 0);
        box.setLayoutParams(bp);
        box.setAlpha(ICON_OFF);
        statusOut[0] = status;
        return box;
    }

    /** On: full icon and a green LIGADO chip; off: dimmed icon. */
    private void paintIcon(View box, TextView status, String name, boolean on) {
        box.setAlpha(on ? ICON_ON : ICON_OFF);
        status.setText(name + (on ? "\nLIGADO" : "\nOFF"));
        ((GradientDrawable) status.getBackground()).setColor(
                on ? Color.argb(190, 30, 120, 40) : Color.argb(120, 10, 8, 6));
        box.performHapticFeedback(HapticFeedbackConstants.KEYBOARD_TAP);
    }

    private void paintToggle(TextView view, String name, boolean on) {
        view.setText(name + (on ? "\nLIGADO" : "\nOFF"));
        ((GradientDrawable) view.getBackground()).setColor(
                on ? Color.argb(150, 30, 120, 40) : FILL_OFF);
        view.performHapticFeedback(HapticFeedbackConstants.KEYBOARD_TAP);
    }

    // ---------------------------------------------------------------- input helpers

    /** Presses keys together (in order) and releases them, as a quick shortcut. */
    private static void tapKeys(int[] keys) {
        for (int i = 0; i < keys.length; i++) {
            final int key = keys[i];
            UI.postDelayed(() -> SDLActivity.onNativeKeyDown(key), 40L * i);
        }
        long up = 40L * keys.length + 80L;
        for (int i = keys.length - 1, n = 0; i >= 0; i--, n++) {
            final int key = keys[i];
            UI.postDelayed(() -> SDLActivity.onNativeKeyUp(key), up + 40L * n);
        }
    }

    private TextView keyButton(String text, int keyCode, int widthDp, int heightDp) {
        TextView view = pill(text, widthDp, heightDp, FILL_OFF);
        view.setOnTouchListener((v, event) -> {
            switch (event.getActionMasked()) {
                case MotionEvent.ACTION_DOWN:
                    v.setAlpha(0.6f);
                    v.performHapticFeedback(HapticFeedbackConstants.KEYBOARD_TAP);
                    SDLActivity.onNativeKeyDown(keyCode);
                    return true;
                case MotionEvent.ACTION_UP:
                case MotionEvent.ACTION_CANCEL:
                    v.setAlpha(1f);
                    SDLActivity.onNativeKeyUp(keyCode);
                    return true;
                default:
                    return true;
            }
        });
        return view;
    }

    private static float aimX = -1f;
    private static float aimY = -1f;

    private static void rightDown() {
        float[] aim = aimPoint();
        if (aim == null) {
            return;
        }
        aimX = aim[0];
        aimY = aim[1];
        if (pvpMode) {
            SDLActivity.onNativeKeyDown(KeyEvent.KEYCODE_CTRL_LEFT);
            ctrlHeld = true;
        }
        SDLActivity.onNativeMouse(0, MotionEvent.ACTION_MOVE, aimX, aimY, false);
        SDLActivity.onNativeMouse(MotionEvent.BUTTON_SECONDARY, MotionEvent.ACTION_DOWN, aimX, aimY, false);
    }

    private static boolean ctrlHeld;

    /** While ATK is held, keep the cursor on the nearest monster as it moves or dies. */
    private static void rightFollow() {
        float[] aim = aimPoint();
        if (aim == null) {
            return;
        }
        aimX = aim[0];
        aimY = aim[1];
        SDLActivity.onNativeMouse(MotionEvent.BUTTON_SECONDARY, MotionEvent.ACTION_MOVE, aimX, aimY, false);
    }

    private static void rightUp() {
        if (aimX >= 0) {
            SDLActivity.onNativeMouse(0, MotionEvent.ACTION_UP, aimX, aimY, false);
        }
        if (ctrlHeld) {
            ctrlHeld = false;
            UI.postDelayed(() -> SDLActivity.onNativeKeyUp(KeyEvent.KEYCODE_CTRL_LEFT), 60);
        }
    }

    /**
     * ATK (slot 0): hold = right button held on the last target (keeps casting).
     * Skill 1-5: tap = select + cast once; long press = assign (Ctrl+number) the skill under the cursor.
     */
    private TextView skillButton(String text, int slot, int sizeDp) {
        TextView view = pill(text, sizeDp, sizeDp,
                slot == 0 ? Color.argb(70, 140, 30, 20) : Color.argb(120, 70, 12, 10));
        if (slot == 0) {
            view.setTextSize(17);
        } else {
            // gold ring like the HUD art; the number stays sharp because it is drawn as text
            // light ring of the same family as ATK: thin gold edge, clear centre (room for the
            // real skill icon later)
            GradientDrawable ring = (GradientDrawable) view.getBackground();
            ring.setStroke(dp(1.6f), Color.argb(210, 214, 168, 74));
            ring.setGradientType(GradientDrawable.RADIAL_GRADIENT);
            ring.setGradientRadius(dp(sizeDp / 2f));
            ring.setColors(new int[]{Color.argb(40, 150, 30, 20), Color.argb(110, 60, 10, 8)});
        }
        final float restAlpha = slot == 0 ? 0.9f : 1f;
        final Runnable[] longPress = {null};
        final Runnable[] follow = {null};
        view.setOnTouchListener((v, event) -> {
            switch (event.getActionMasked()) {
                case MotionEvent.ACTION_DOWN:
                    v.setAlpha(0.6f);
                    v.performHapticFeedback(HapticFeedbackConstants.KEYBOARD_TAP);
                    if (slot == 0) {
                        setAttack(attackMode()); // the game attacks the nearest target while held
                        follow[0] = new Runnable() {
                            @Override
                            public void run() {
                                setAttack(attackMode()); // renew; the game stops if this stops
                                UI.postDelayed(this, 150);
                            }
                        };
                        UI.postDelayed(follow[0], 150);
                    } else {
                        longPress[0] = () -> {
                            longPress[0] = null;
                            try {
                                nativeAssignSkill(slot); // the skill selected now goes on this number
                            } catch (Throwable ignored) {
                                // game library not ready
                            }
                            v.performHapticFeedback(HapticFeedbackConstants.LONG_PRESS);
                            Toast.makeText(this, "Skill colocada no botão " + slot, Toast.LENGTH_SHORT).show();
                        };
                        UI.postDelayed(longPress[0], 550);
                    }
                    return true;
                case MotionEvent.ACTION_UP:
                case MotionEvent.ACTION_CANCEL:
                    v.setAlpha(restAlpha);
                    if (slot == 0) {
                        if (follow[0] != null) {
                            UI.removeCallbacks(follow[0]);
                            follow[0] = null;
                        }
                        setAttack(0);
                    } else if (longPress[0] != null) {
                        // short tap: choose the skill, then cast it on the last target
                        UI.removeCallbacks(longPress[0]);
                        longPress[0] = null;
                        boolean gridOpen = false;
                        try {
                            gridOpen = nativeSkillGridOpen();
                        } catch (Throwable ignored) {
                            // game library not ready
                        }
                        if (gridOpen) {
                            // skill list open: the skill just tapped in it goes on this number
                            try {
                                nativeAssignSkill(slot);
                            } catch (Throwable ignored) {
                                // game library not ready
                            }
                            Toast.makeText(this, "Skill colocada no botão " + slot, Toast.LENGTH_SHORT).show();
                            return true;
                        }
                        int key = KeyEvent.KEYCODE_0 + slot;
                        SDLActivity.onNativeKeyDown(key);
                        UI.postDelayed(() -> SDLActivity.onNativeKeyUp(key), 60);
                        UI.postDelayed(GameActivity::attackOnce, 100); // after the skill is selected
                    }
                    return true;
                default:
                    return true;
            }
        });
        return view;
    }

    // ---------------------------------------------------------------- joystick

    /**
     * Virtual stick: holds the left mouse button on the ground in the stick's direction, around the
     * hero (who stays near the middle of the screen), so the character walks that way.
     */
    final class Joystick extends View {
        private final Bitmap base = asset("ui/joystick_base.png");
        private final Bitmap knob = asset("ui/joystick_knob.png");
        private final Paint paint = new Paint(Paint.FILTER_BITMAP_FLAG | Paint.ANTI_ALIAS_FLAG);
        private final RectF rect = new RectF();
        private float dx;
        private float dy;
        private boolean held;
        private boolean walking;
        private float tx;
        private float ty;

        Joystick(Context context) {
            super(context);
        }

        private Bitmap asset(String path) {
            try (InputStream in = getAssets().open(path)) {
                return BitmapFactory.decodeStream(in);
            } catch (Exception e) {
                return null;
            }
        }

        private float ox;
        private float oy;

        @Override
        protected void onDraw(Canvas canvas) {
            if (!held) {
                return; // invisible until the thumb touches the lower left of the screen
            }
            float r = dp(68);
            paint.setAlpha(150);
            if (base != null) {
                rect.set(ox - r, oy - r, ox + r, oy + r);
                canvas.drawBitmap(base, null, rect, paint);
            }
            float kr = r * 0.62f;
            float kx = ox + dx * r * 0.55f;
            float ky = oy + dy * r * 0.55f;
            paint.setAlpha(190);
            if (knob != null) {
                rect.set(kx - kr, ky - kr, kx + kr, ky + kr);
                canvas.drawBitmap(knob, null, rect, paint);
            }
        }

        @Override
        public boolean onTouchEvent(MotionEvent event) {
            float r = dp(68);
            switch (event.getActionMasked()) {
                case MotionEvent.ACTION_DOWN:
                    ox = event.getX();
                    oy = event.getY();
                    held = true;
                    dx = 0;
                    dy = 0;
                    invalidate();
                    return true;
                case MotionEvent.ACTION_MOVE: {
                    float x = (event.getX() - ox) / r;
                    float y = (event.getY() - oy) / r;
                    float len = (float) Math.hypot(x, y);
                    if (len > 1f) {
                        x /= len;
                        y /= len;
                        len = 1f;
                    }
                    dx = x;
                    dy = y;
                    if (len > 0.2f) {
                        walk(x / len, y / len);
                    } else {
                        stop();
                    }
                    invalidate();
                    return true;
                }
                case MotionEvent.ACTION_UP:
                case MotionEvent.ACTION_CANCEL:
                    held = false;
                    dx = 0;
                    dy = 0;
                    stop();
                    invalidate();
                    return true;
                default:
                    return true;
            }
        }

        private void walk(float ux, float uy) {
            View game = mSurface;
            if (game == null) {
                return;
            }
            float w = game.getWidth();
            float h = game.getHeight();
            float cx = w * 0.5f;
            float cy = h * 0.46f;
            try {
                float[] aim = nativeAim();
                if (aim != null && aim[2] >= 0) {
                    cx = aim[2]; // the hero's real place on screen
                    cy = aim[3];
                }
            } catch (Throwable ignored) {
                // keep the middle of the screen
            }
            float reach = h * 0.28f;
            tx = cx + ux * reach * 1.25f;
            ty = cy + uy * reach;
            if (!walking) {
                SDLActivity.onNativeMouse(0, MotionEvent.ACTION_MOVE, tx, ty, false);
                SDLActivity.onNativeMouse(MotionEvent.BUTTON_PRIMARY, MotionEvent.ACTION_DOWN, tx, ty, false);
                walking = true;
            } else {
                SDLActivity.onNativeMouse(MotionEvent.BUTTON_PRIMARY, MotionEvent.ACTION_MOVE, tx, ty, false);
            }
        }

        private void stop() {
            if (walking) {
                SDLActivity.onNativeMouse(0, MotionEvent.ACTION_UP, tx, ty, false);
                walking = false;
            }
        }
    }

    // ---------------------------------------------------------------- game surface

    /** The game surface: remembers where the finger last touched (skill target), then acts like SDL's. */
    static final class GameSurface extends SDLSurface {
        GameSurface(Context context) {
            super(context);
        }

        @Override
        public boolean onTouch(View v, MotionEvent event) {
            int action = event.getActionMasked();
            if (action == MotionEvent.ACTION_DOWN || action == MotionEvent.ACTION_MOVE) {
                lastX = event.getX(0);
                lastY = event.getY(0);
            }
            return super.onTouch(v, event);
        }
    }
}
