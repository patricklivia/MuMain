package com.eminence.mumobile;

import android.content.Context;
import android.graphics.Color;
import android.graphics.drawable.GradientDrawable;
import android.os.Bundle;
import android.os.Handler;
import android.os.Looper;
import android.view.Gravity;
import android.view.KeyEvent;
import android.view.MotionEvent;
import android.view.View;
import android.view.ViewGroup;
import android.widget.FrameLayout;
import android.widget.LinearLayout;
import android.widget.TextView;

import org.libsdl.app.SDLActivity;
import org.libsdl.app.SDLSurface;

/**
 * The game (the PC client in libmain.so) with a touch layer on top.
 *
 * Tap = left click, as on the PC: walk, basic attack, talk, pick up, use windows.
 * Skill buttons 1-5: pick that skill and cast it where you last touched (hold to keep casting).
 * ATK: cast the current skill again at the last touched spot. Side buttons send the PC keys:
 * potions Q W E R, and C (character), V (inventory), M (move), MAPA (Tab), ENTER (chat) and ESC.
 */
public class GameActivity extends SDLActivity {

    private static final Handler UI = new Handler(Looper.getMainLooper());

    /** Last place a finger touched the game, in window pixels: where skills are aimed. */
    static volatile float lastX = -1f;
    static volatile float lastY = -1f;

    /**
     * Presses a key for a moment. Called from the game (JNI) when the on-screen keyboard's Enter
     * arrives as text, so the game sees a real Enter press.
     */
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
        super.onCreate(savedInstanceState);
        if (mLayout != null) {
            mLayout.addView(buildOverlay(), new ViewGroup.LayoutParams(
                    ViewGroup.LayoutParams.MATCH_PARENT, ViewGroup.LayoutParams.MATCH_PARENT));
        }
    }

    private int dp(int value) {
        return Math.round(value * getResources().getDisplayMetrics().density);
    }

    private View buildOverlay() {
        FrameLayout overlay = new FrameLayout(this);
        overlay.setClickable(false);

        // Top right: windows and menus.
        LinearLayout menus = new LinearLayout(this);
        menus.setOrientation(LinearLayout.HORIZONTAL);
        menus.addView(keyButton("C", KeyEvent.KEYCODE_C, 40, 40));
        menus.addView(keyButton("V", KeyEvent.KEYCODE_V, 40, 40));
        menus.addView(keyButton("M", KeyEvent.KEYCODE_M, 40, 40));
        menus.addView(keyButton("MAPA", KeyEvent.KEYCODE_TAB, 52, 40));
        menus.addView(keyButton("ENTER", KeyEvent.KEYCODE_ENTER, 60, 40));
        menus.addView(keyButton("ESC", KeyEvent.KEYCODE_ESCAPE, 44, 40));
        overlay.addView(menus, params(Gravity.TOP | Gravity.END, 0, dp(4), dp(6), 0));

        // Second row: automation. AUTO POT = Shift+Q (Eminence), HELPER = Home (start/stop MU Helper),
        // CONFIG = Z (MU Helper settings window).
        LinearLayout auto = new LinearLayout(this);
        auto.setOrientation(LinearLayout.HORIZONTAL);
        auto.addView(comboButton("AUTO POT", new int[]{KeyEvent.KEYCODE_SHIFT_LEFT, KeyEvent.KEYCODE_Q}, 74, 36));
        auto.addView(comboButton("HELPER", new int[]{KeyEvent.KEYCODE_MOVE_HOME}, 64, 36));
        auto.addView(comboButton("CONFIG", new int[]{KeyEvent.KEYCODE_Z}, 60, 36));
        overlay.addView(auto, params(Gravity.TOP | Gravity.END, 0, dp(50), dp(6), 0));

        // Right side: skills 1-5 and ATK, in a 2-column grid that always fits on screen.
        LinearLayout skills = new LinearLayout(this);
        skills.setOrientation(LinearLayout.VERTICAL);
        int[][] grid = {{1, 2}, {3, 4}, {5, 0}};
        for (int[] row : grid) {
            LinearLayout line = new LinearLayout(this);
            line.setOrientation(LinearLayout.HORIZONTAL);
            for (int slot : row) {
                line.addView(slot == 0 ? skillButton("ATK", 0) : skillButton(String.valueOf(slot), slot));
            }
            skills.addView(line);
        }
        overlay.addView(skills, params(Gravity.CENTER_VERTICAL | Gravity.END, 0, dp(10), dp(6), 0));

        // Left edge: potions.
        LinearLayout potions = new LinearLayout(this);
        potions.setOrientation(LinearLayout.VERTICAL);
        potions.addView(keyButton("Q", KeyEvent.KEYCODE_Q, 44, 44));
        potions.addView(keyButton("W", KeyEvent.KEYCODE_W, 44, 44));
        potions.addView(keyButton("E", KeyEvent.KEYCODE_E, 44, 44));
        potions.addView(keyButton("R", KeyEvent.KEYCODE_R, 44, 44));
        overlay.addView(potions, params(Gravity.CENTER_VERTICAL | Gravity.START, dp(6), 0, 0, 0));

        return overlay;
    }

    private FrameLayout.LayoutParams params(int gravity, int left, int top, int right, int bottom) {
        FrameLayout.LayoutParams p = new FrameLayout.LayoutParams(
                ViewGroup.LayoutParams.WRAP_CONTENT, ViewGroup.LayoutParams.WRAP_CONTENT, gravity);
        p.setMargins(left, top, right, bottom);
        return p;
    }

    private TextView label(String text, int widthDp, int heightDp, boolean strong) {
        TextView view = new TextView(this);
        view.setText(text);
        view.setGravity(Gravity.CENTER);
        view.setTextColor(Color.rgb(240, 220, 170));
        view.setTextSize(text.length() > 3 ? 11 : 15);
        GradientDrawable background = new GradientDrawable();
        background.setColor(strong ? Color.argb(150, 110, 25, 15) : Color.argb(110, 20, 16, 12));
        background.setStroke(dp(1), Color.argb(170, 200, 160, 90));
        background.setCornerRadius(dp(heightDp / 2));
        view.setBackground(background);
        LinearLayout.LayoutParams p = new LinearLayout.LayoutParams(dp(widthDp), dp(heightDp));
        p.setMargins(dp(3), dp(3), dp(3), dp(3));
        view.setLayoutParams(p);
        return view;
    }

    private TextView keyButton(String text, int keyCode, int widthDp, int heightDp) {
        TextView view = label(text, widthDp, heightDp, false);
        view.setOnTouchListener((v, event) -> {
            switch (event.getActionMasked()) {
                case MotionEvent.ACTION_DOWN:
                    v.setAlpha(0.6f);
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

    /** Presses keys together (in order) on touch, releases them on lift: for Shift+Q and similar. */
    private TextView comboButton(String text, int[] keys, int widthDp, int heightDp) {
        TextView view = label(text, widthDp, heightDp, false);
        view.setOnTouchListener((v, event) -> {
            switch (event.getActionMasked()) {
                case MotionEvent.ACTION_DOWN:
                    v.setAlpha(0.6f);
                    for (int i = 0; i < keys.length; i++) {
                        final int key = keys[i];
                        UI.postDelayed(() -> SDLActivity.onNativeKeyDown(key), 40L * i);
                    }
                    return true;
                case MotionEvent.ACTION_UP:
                case MotionEvent.ACTION_CANCEL:
                    v.setAlpha(1f);
                    for (int i = keys.length - 1, n = 0; i >= 0; i--, n++) {
                        final int key = keys[i];
                        UI.postDelayed(() -> SDLActivity.onNativeKeyUp(key), 90L + 40L * n);
                    }
                    return true;
                default:
                    return true;
            }
        });
        return view;
    }

    /** Skill slot (1-5), or 0 for ATK: right mouse button held at the last touched spot. */
    private TextView skillButton(String text, int slot) {
        TextView view = label(text, 54, 54, true);
        view.setOnTouchListener((v, event) -> {
            switch (event.getActionMasked()) {
                case MotionEvent.ACTION_DOWN: {
                    v.setAlpha(0.6f);
                    long delay = 0;
                    if (slot > 0) {
                        int key = KeyEvent.KEYCODE_0 + slot;
                        SDLActivity.onNativeKeyDown(key);
                        UI.postDelayed(() -> SDLActivity.onNativeKeyUp(key), 50);
                        delay = 110;
                    }
                    UI.postDelayed(() -> {
                        if (lastX < 0) {
                            return;
                        }
                        SDLActivity.onNativeMouse(0, MotionEvent.ACTION_MOVE, lastX, lastY, false);
                        SDLActivity.onNativeMouse(MotionEvent.BUTTON_SECONDARY, MotionEvent.ACTION_DOWN, lastX, lastY, false);
                    }, delay);
                    return true;
                }
                case MotionEvent.ACTION_UP:
                case MotionEvent.ACTION_CANCEL:
                    v.setAlpha(1f);
                    UI.postDelayed(() -> SDLActivity.onNativeMouse(0, MotionEvent.ACTION_UP, lastX, lastY, false), 130);
                    return true;
                default:
                    return true;
            }
        });
        return view;
    }

    /** The game surface: remembers where the finger last touched, then behaves like SDL's. */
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
