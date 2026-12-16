package com.managercreadores.movil;

import android.graphics.Color;
import android.graphics.drawable.GradientDrawable;
import android.os.Bundle;
import android.view.Gravity;
import android.view.KeyEvent;
import android.view.MotionEvent;
import android.view.View;
import android.widget.FrameLayout;
import android.widget.TextView;

import org.libsdl.app.SDLActivity;

// SDL2 va enlazado estático dentro de libmain.so (libc++_shared.so la carga el sistema como dependencia).
// Encima de la vista de SDL van los controles táctiles: cruceta, OK (Enter) y volver (Esc). Los menús también se
// manejan tocando los botones directamente (eso lo resuelve el juego, en Gui2Task).
public class MainActivity extends SDLActivity {
    private FrameLayout pad;

    @Override
    protected String[] getLibraries() {
        return new String[] { "main" };
    }

    @Override
    protected void onCreate(Bundle savedInstanceState) {
        super.onCreate(savedInstanceState);
        if (mLayout == null) return; // SDL no pudo arrancar (muestra su propio aviso)
        pad = new FrameLayout(this);
        int s = dp(58), m = dp(14);
        // cruceta abajo a la izquierda
        add("▲", KeyEvent.KEYCODE_DPAD_UP, s, Gravity.BOTTOM | Gravity.START, m + s, m + 2 * s);
        add("◀", KeyEvent.KEYCODE_DPAD_LEFT, s, Gravity.BOTTOM | Gravity.START, m, m + s);
        add("▶", KeyEvent.KEYCODE_DPAD_RIGHT, s, Gravity.BOTTOM | Gravity.START, m + 2 * s, m + s);
        add("▼", KeyEvent.KEYCODE_DPAD_DOWN, s, Gravity.BOTTOM | Gravity.START, m + s, m);
        // OK y volver abajo a la derecha
        add("OK", KeyEvent.KEYCODE_ENTER, dp(70), Gravity.BOTTOM | Gravity.END, m, m + dp(8));
        add("↩", KeyEvent.KEYCODE_ESCAPE, s, Gravity.BOTTOM | Gravity.END, m + dp(84), m);
        mLayout.addView(pad, new FrameLayout.LayoutParams(FrameLayout.LayoutParams.MATCH_PARENT, FrameLayout.LayoutParams.MATCH_PARENT));
    }

    private int dp(int v) {
        return Math.round(v * getResources().getDisplayMetrics().density);
    }

    // botón redondo semitransparente que, mientras se aprieta, manda la tecla al juego
    private void add(String label, final int keycode, int size, int gravity, int side, int bottom) {
        TextView b = new TextView(this);
        b.setText(label);
        b.setTextColor(Color.WHITE);
        b.setTextSize(label.length() > 1 ? 16 : 20);
        b.setGravity(Gravity.CENTER);
        GradientDrawable bg = new GradientDrawable();
        bg.setShape(GradientDrawable.OVAL);
        bg.setColor(0x55000000);
        bg.setStroke(dp(2), 0x99E0B44C);
        b.setBackground(bg);
        b.setAlpha(0.75f);
        b.setOnTouchListener(new View.OnTouchListener() {
            @Override
            public boolean onTouch(View v, MotionEvent e) {
                switch (e.getActionMasked()) {
                    case MotionEvent.ACTION_DOWN: v.setAlpha(1f); SDLActivity.onNativeKeyDown(keycode); return true;
                    case MotionEvent.ACTION_UP:
                    case MotionEvent.ACTION_CANCEL: v.setAlpha(0.75f); SDLActivity.onNativeKeyUp(keycode); return true;
                }
                return true;
            }
        });
        FrameLayout.LayoutParams lp = new FrameLayout.LayoutParams(size, size, gravity);
        if ((gravity & Gravity.END) == Gravity.END) lp.rightMargin = side; else lp.leftMargin = side;
        lp.bottomMargin = bottom;
        pad.addView(b, lp);
    }

    // el botón/gesto Atrás del sistema funciona como Esc (volver en los menús, pausa en el partido)
    @Override
    public boolean dispatchKeyEvent(KeyEvent event) {
        if (event.getKeyCode() == KeyEvent.KEYCODE_BACK) {
            if (event.getAction() == KeyEvent.ACTION_DOWN && event.getRepeatCount() == 0) SDLActivity.onNativeKeyDown(KeyEvent.KEYCODE_ESCAPE);
            else if (event.getAction() == KeyEvent.ACTION_UP) SDLActivity.onNativeKeyUp(KeyEvent.KEYCODE_ESCAPE);
            return true;
        }
        return super.dispatchKeyEvent(event);
    }

    @Override
    public void onBackPressed() {
        // lo maneja dispatchKeyEvent; sin esto SDL cerraría la actividad
    }
}
