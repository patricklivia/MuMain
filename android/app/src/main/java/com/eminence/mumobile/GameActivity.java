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
        super.onCreate(savedInstanceState);
        if (mLayout != null) {
            mLayout.addView(buildOverlay(), new ViewGroup.LayoutParams(
                    ViewGroup.LayoutParams.MATCH_PARENT, ViewGroup.LayoutParams.MATCH_PARENT));
        }
    }

    private int dp(float value) {
        return Math.round(value * getResources().getDisplayMetrics().density);
    }

    // ---------------------------------------------------------------- layout

    private View buildOverlay() {
        FrameLayout overlay = new FrameLayout(this);
        overlay.setClickable(false);

        // Top right: windows and menus.
        LinearLayout menus = row();
        menus.addView(keyButton("C", KeyEvent.KEYCODE_C, 40, 40));
        menus.addView(keyButton("V", KeyEvent.KEYCODE_V, 40, 40));
        menus.addView(keyButton("M", KeyEvent.KEYCODE_M, 40, 40));
        menus.addView(keyButton("MAPA", KeyEvent.KEYCODE_TAB, 54, 40));
        menus.addView(keyButton("ENTER", KeyEvent.KEYCODE_ENTER, 60, 40));
        menus.addView(keyButton("ESC", KeyEvent.KEYCODE_ESCAPE, 46, 40));
        overlay.addView(menus, at(Gravity.TOP | Gravity.END, 0, 4, 6, 0));

        // Under it: automation, big and coloured by state.
        LinearLayout auto = row();
        TextView helper = pill("HELPER\nOFF", 86, 46, Color.argb(170, 40, 34, 26));
        helper.setOnClickListener(v -> {
            tapKeys(new int[]{KeyEvent.KEYCODE_MOVE_HOME});
            helperOn = !helperOn;
            paintToggle((TextView) v, "HELPER", helperOn);
        });
        TextView config = pill("CONFIG\nHELPER", 74, 46, Color.argb(150, 20, 16, 12));
        config.setOnClickListener(v -> tapKeys(new int[]{KeyEvent.KEYCODE_Z}));
        TextView pot = pill("AUTO POT\nOFF", 86, 46, Color.argb(170, 40, 34, 26));
        pot.setOnClickListener(v -> {
            tapKeys(new int[]{KeyEvent.KEYCODE_SHIFT_LEFT, KeyEvent.KEYCODE_Q});
            autoPotOn = !autoPotOn;
            paintToggle((TextView) v, "AUTO POT", autoPotOn);
        });
        auto.addView(pot);
        auto.addView(config);
        auto.addView(helper);
        overlay.addView(auto, at(Gravity.TOP | Gravity.END, 0, 52, 6, 0));

        // Left: potions above the joystick.
        LinearLayout potions = row();
        potions.addView(keyButton("Q", KeyEvent.KEYCODE_Q, 46, 46));
        potions.addView(keyButton("W", KeyEvent.KEYCODE_W, 46, 46));
        potions.addView(keyButton("E", KeyEvent.KEYCODE_E, 46, 46));
        potions.addView(keyButton("R", KeyEvent.KEYCODE_R, 46, 46));
        overlay.addView(potions, at(Gravity.BOTTOM | Gravity.START, 10, 0, 0, 178));

        Joystick stick = new Joystick(this);
        overlay.addView(stick, at(Gravity.BOTTOM | Gravity.START, 18, 0, 0, 14, 160, 160));

        // Right: ATK with the five skills around it.
        TextView atk = skillButton("ATK", 0, 80);
        overlay.addView(atk, at(Gravity.BOTTOM | Gravity.END, 0, 0, 16, 26, 80, 80));
        int[][] spots = { // right, bottom margins (dp) for skills 1..5
                {106, 22}, {96, 96}, {24, 116}, {176, 30}, {164, 104}};
        for (int i = 0; i < 5; i++) {
            TextView skill = skillButton(String.valueOf(i + 1), i + 1, 56);
            overlay.addView(skill, at(Gravity.BOTTOM | Gravity.END, 0, 0, spots[i][0], spots[i][1], 56, 56));
        }
        return overlay;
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
        view.setTextColor(GOLD);
        view.setTextSize(text.replace("\n", "").length() > 3 ? 11 : 16);
        view.setShadowLayer(3f, 0f, 1f, Color.BLACK);
        GradientDrawable background = new GradientDrawable();
        background.setColor(fill);
        background.setStroke(dp(1.5f), Color.argb(200, 210, 170, 90));
        background.setCornerRadius(dp(Math.min(widthDp, heightDp) / 2f));
        view.setBackground(background);
        LinearLayout.LayoutParams p = new LinearLayout.LayoutParams(dp(widthDp), dp(heightDp));
        p.setMargins(dp(3), dp(3), dp(3), dp(3));
        view.setLayoutParams(p);
        return view;
    }

    private void paintToggle(TextView view, String name, boolean on) {
        view.setText(name + (on ? "\nLIGADO" : "\nOFF"));
        ((GradientDrawable) view.getBackground()).setColor(
                on ? Color.argb(220, 30, 120, 40) : Color.argb(170, 40, 34, 26));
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
        TextView view = pill(text, widthDp, heightDp, Color.argb(120, 20, 16, 12));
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

    private static void rightDown() {
        if (lastX < 0) {
            return;
        }
        SDLActivity.onNativeMouse(0, MotionEvent.ACTION_MOVE, lastX, lastY, false);
        SDLActivity.onNativeMouse(MotionEvent.BUTTON_SECONDARY, MotionEvent.ACTION_DOWN, lastX, lastY, false);
    }

    private static void rightUp() {
        if (lastX < 0) {
            return;
        }
        SDLActivity.onNativeMouse(0, MotionEvent.ACTION_UP, lastX, lastY, false);
    }

    /**
     * ATK (slot 0): hold = right button held on the last target (keeps casting).
     * Skill 1-5: tap = select + cast once; long press = assign (Ctrl+number) the skill under the cursor.
     */
    private TextView skillButton(String text, int slot, int sizeDp) {
        TextView view = pill(text, sizeDp, sizeDp,
                slot == 0 ? Color.argb(190, 140, 30, 20) : Color.argb(170, 90, 22, 14));
        if (slot == 0) {
            view.setTextSize(17);
        }
        final Runnable[] longPress = {null};
        view.setOnTouchListener((v, event) -> {
            switch (event.getActionMasked()) {
                case MotionEvent.ACTION_DOWN:
                    v.setAlpha(0.6f);
                    v.performHapticFeedback(HapticFeedbackConstants.KEYBOARD_TAP);
                    if (slot == 0) {
                        rightDown();
                    } else {
                        longPress[0] = () -> {
                            longPress[0] = null;
                            tapKeys(new int[]{KeyEvent.KEYCODE_CTRL_LEFT, KeyEvent.KEYCODE_0 + slot});
                            v.performHapticFeedback(HapticFeedbackConstants.LONG_PRESS);
                            Toast.makeText(this, "Skill colocada no botão " + slot, Toast.LENGTH_SHORT).show();
                        };
                        UI.postDelayed(longPress[0], 550);
                    }
                    return true;
                case MotionEvent.ACTION_UP:
                case MotionEvent.ACTION_CANCEL:
                    v.setAlpha(1f);
                    if (slot == 0) {
                        UI.postDelayed(GameActivity::rightUp, 120);
                    } else if (longPress[0] != null) {
                        // short tap: choose the skill, then cast it on the last target
                        UI.removeCallbacks(longPress[0]);
                        longPress[0] = null;
                        int key = KeyEvent.KEYCODE_0 + slot;
                        SDLActivity.onNativeKeyDown(key);
                        UI.postDelayed(() -> SDLActivity.onNativeKeyUp(key), 60);
                        UI.postDelayed(GameActivity::rightDown, 120);
                        UI.postDelayed(GameActivity::rightUp, 260);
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

        @Override
        protected void onDraw(Canvas canvas) {
            float cx = getWidth() / 2f;
            float cy = getHeight() / 2f;
            float r = Math.min(cx, cy);
            paint.setAlpha(held ? 235 : 170);
            if (base != null) {
                rect.set(cx - r, cy - r, cx + r, cy + r);
                canvas.drawBitmap(base, null, rect, paint);
            }
            float kr = r * 0.62f;
            float kx = cx + dx * r * 0.55f;
            float ky = cy + dy * r * 0.55f;
            if (knob != null) {
                rect.set(kx - kr, ky - kr, kx + kr, ky + kr);
                canvas.drawBitmap(knob, null, rect, paint);
            }
        }

        @Override
        public boolean onTouchEvent(MotionEvent event) {
            float cx = getWidth() / 2f;
            float cy = getHeight() / 2f;
            float r = Math.min(cx, cy);
            switch (event.getActionMasked()) {
                case MotionEvent.ACTION_DOWN:
                case MotionEvent.ACTION_MOVE: {
                    held = true;
                    float x = (event.getX() - cx) / r;
                    float y = (event.getY() - cy) / r;
                    float len = (float) Math.hypot(x, y);
                    if (len > 1f) {
                        x /= len;
                        y /= len;
                        len = 1f;
                    }
                    dx = x;
                    dy = y;
                    if (len > 0.25f) {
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
            // the hero stands a little above the middle of the screen
            float reach = h * 0.30f;
            tx = w * 0.5f + ux * reach * 1.25f;
            ty = h * 0.46f + uy * reach;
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
