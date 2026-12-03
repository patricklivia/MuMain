package com.eminence.mumobile;

import android.content.Context;
import android.graphics.Color;
import android.graphics.drawable.GradientDrawable;
import android.os.Bundle;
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
 * A tap is a left click (move, attack, talk, pick up), as on the PC. The "SKILL" button switches
 * touches to the right mouse button, which casts the selected skill where you touch (hold to keep
 * casting). Side buttons send the PC keys: potions Q W E R, skills 1-5, and C / V / Enter / Esc.
 */
public class GameActivity extends SDLActivity {

    /** When true, finger touches on the game act as the right mouse button. */
    static volatile boolean skillMode;

    private TextView skillButton;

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
        menus.addView(keyButton("C", KeyEvent.KEYCODE_C, 40));
        menus.addView(keyButton("V", KeyEvent.KEYCODE_V, 40));
        menus.addView(keyButton("CHAT", KeyEvent.KEYCODE_ENTER, 40));
        menus.addView(keyButton("ESC", KeyEvent.KEYCODE_ESCAPE, 40));
        overlay.addView(menus, params(Gravity.TOP | Gravity.END, 0, dp(6), dp(6), 0));

        // Right edge: skill mode and skill slots 1-5.
        LinearLayout skills = new LinearLayout(this);
        skills.setOrientation(LinearLayout.VERTICAL);
        skills.setGravity(Gravity.CENTER_HORIZONTAL);
        skillButton = label("SKILL", 64);
        skillButton.setOnClickListener(v -> setSkillMode(!skillMode));
        skills.addView(skillButton);
        LinearLayout slots = new LinearLayout(this);
        slots.setOrientation(LinearLayout.HORIZONTAL);
        for (int i = 1; i <= 5; i++) {
            slots.addView(keyButton(String.valueOf(i), KeyEvent.KEYCODE_0 + i, 38));
        }
        skills.addView(slots);
        overlay.addView(skills, params(Gravity.CENTER_VERTICAL | Gravity.END, 0, 0, dp(6), 0));

        // Left edge: potions.
        LinearLayout potions = new LinearLayout(this);
        potions.setOrientation(LinearLayout.VERTICAL);
        potions.addView(keyButton("Q", KeyEvent.KEYCODE_Q, 44));
        potions.addView(keyButton("W", KeyEvent.KEYCODE_W, 44));
        potions.addView(keyButton("E", KeyEvent.KEYCODE_E, 44));
        potions.addView(keyButton("R", KeyEvent.KEYCODE_R, 44));
        overlay.addView(potions, params(Gravity.CENTER_VERTICAL | Gravity.START, dp(6), 0, 0, 0));

        setSkillMode(false);
        return overlay;
    }

    private FrameLayout.LayoutParams params(int gravity, int left, int top, int right, int bottom) {
        FrameLayout.LayoutParams p = new FrameLayout.LayoutParams(
                ViewGroup.LayoutParams.WRAP_CONTENT, ViewGroup.LayoutParams.WRAP_CONTENT, gravity);
        p.setMargins(left, top, right, bottom);
        return p;
    }

    private TextView label(String text, int sizeDp) {
        TextView view = new TextView(this);
        view.setText(text);
        view.setGravity(Gravity.CENTER);
        view.setTextColor(Color.rgb(240, 220, 170));
        view.setTextSize(sizeDp >= 60 ? 15 : 13);
        GradientDrawable background = new GradientDrawable();
        background.setColor(Color.argb(110, 20, 16, 12));
        background.setStroke(dp(1), Color.argb(170, 200, 160, 90));
        background.setCornerRadius(dp(10));
        view.setBackground(background);
        LinearLayout.LayoutParams p = new LinearLayout.LayoutParams(dp(sizeDp), dp(sizeDp));
        p.setMargins(dp(3), dp(3), dp(3), dp(3));
        view.setLayoutParams(p);
        return view;
    }

    private TextView keyButton(String text, int keyCode, int sizeDp) {
        TextView view = label(text, sizeDp);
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

    private void setSkillMode(boolean enabled) {
        skillMode = enabled;
        if (skillButton != null) {
            GradientDrawable background = (GradientDrawable) skillButton.getBackground();
            background.setColor(enabled ? Color.argb(200, 150, 30, 20) : Color.argb(110, 20, 16, 12));
            skillButton.setText(enabled ? "SKILL\nON" : "SKILL");
        }
    }

    /** The game surface: in skill mode a single finger acts as the right mouse button. */
    static final class GameSurface extends SDLSurface {
        private static final int BUTTON_RIGHT = MotionEvent.BUTTON_SECONDARY;
        private boolean rightDown;

        GameSurface(Context context) {
            super(context);
        }

        @Override
        public boolean onTouch(View v, MotionEvent event) {
            if (!skillMode || event.getToolType(0) != MotionEvent.TOOL_TYPE_FINGER || event.getPointerCount() > 1) {
                if (rightDown) {
                    SDLActivity.onNativeMouse(0, MotionEvent.ACTION_UP, event.getX(0), event.getY(0), false);
                    rightDown = false;
                }
                return super.onTouch(v, event);
            }
            float x = event.getX(0);
            float y = event.getY(0);
            switch (event.getActionMasked()) {
                case MotionEvent.ACTION_DOWN:
                    // Move the cursor first, so the skill goes where the finger is.
                    SDLActivity.onNativeMouse(0, MotionEvent.ACTION_MOVE, x, y, false);
                    SDLActivity.onNativeMouse(BUTTON_RIGHT, MotionEvent.ACTION_DOWN, x, y, false);
                    rightDown = true;
                    break;
                case MotionEvent.ACTION_MOVE:
                    SDLActivity.onNativeMouse(BUTTON_RIGHT, MotionEvent.ACTION_MOVE, x, y, false);
                    break;
                case MotionEvent.ACTION_UP:
                case MotionEvent.ACTION_CANCEL:
                    SDLActivity.onNativeMouse(0, MotionEvent.ACTION_UP, x, y, false);
                    rightDown = false;
                    break;
                default:
                    break;
            }
            return true;
        }
    }
}
