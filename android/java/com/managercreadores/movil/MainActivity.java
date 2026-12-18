package com.managercreadores.movil;

import android.graphics.Color;
import android.graphics.drawable.GradientDrawable;
import android.os.Bundle;
import android.os.Handler;
import android.os.Looper;
import android.view.Gravity;
import android.view.KeyEvent;
import android.view.MotionEvent;
import android.view.View;
import android.widget.FrameLayout;
import android.widget.TextView;

import org.libsdl.app.SDLActivity;

// SDL2 va enlazado estático dentro de libmain.so (libc++_shared.so la carga el sistema como dependencia).
// Encima de la vista de SDL van los controles táctiles. En los menús todo se maneja tocando (lo resuelve el juego, en
// Gui2Task): a la vista quedan volver (Esc) y un botón que muestra u oculta la cruceta y el OK (Enter).
// Cuando una persona maneja un equipo en el partido, como en FC Mobile: joystick flotante a la izquierda y botones de
// acción a la derecha, que cambian entre ataque y defensa (el juego avisa en nativePadMode, hid/keyboard.cpp).
public class MainActivity extends SDLActivity {
    private FrameLayout pad, keys, matchPad;
    private final Handler handler = new Handler(Looper.getMainLooper());
    private int padMode = -1;
    private boolean faceUp; // doble toque en el stick: regate de frente (Regate apretado mientras siga el dedo)

    // funciones del juego (e_ButtonFunction, hid/ihidevice.hpp)
    static final int F_LONGPASS = 4, F_HIGHPASS = 5, F_SHORTPASS = 6, F_SHOT = 7, F_SLIDING = 9, F_PRESSURE = 10,
                     F_TEAMPRESSURE = 11, F_SWITCH = 12, F_SPECIAL = 13, F_SPRINT = 14, F_DRIBBLE = 15, F_SELECT = 16;
    private TextView spinButton; // EFECTO: solo en tiros libres con aro (nativePadMode trae 8 = se puede, 16 = prendido)

    public static native void nativeStick(float x, float y);
    public static native void nativeButton(int function, boolean down);
    public static native int nativePadMode();

    // deslizar el dedo sobre un botón (como en FC Mobile): aprieta además estas funciones; el juego las toma como modificadores
    // de la acción que se está cargando (humancontroller.cpp: Habilidad + tiro = picada, Regate + tiro = colocado, etc.)
    private static class Swipe {
        final String label; final int[] funcs;
        Swipe(String label, int... funcs) { this.label = label; this.funcs = funcs; }
    }
    // un botón de acción; [0] atacando, [1] defendiendo. swipes: arriba, abajo, izquierda, derecha (null = nada)
    private static class Action {
        TextView view;
        final String[] label = new String[2], hint = new String[2];
        final int[] main = new int[2];
        final Swipe[][] swipes = new Swipe[2][];
        final java.util.ArrayList<Integer> pressed = new java.util.ArrayList<>();
        int side;
        float x0, y0;
        boolean swiped;
    }
    static final int UP = 0, DOWN = 1, LEFT = 2, RIGHT = 3;
    private static Swipe[] swipes(Swipe up, Swipe down, Swipe left, Swipe right) { return new Swipe[] { up, down, left, right }; }
    private final java.util.ArrayList<Action> actions = new java.util.ArrayList<>();

    @Override
    protected String[] getLibraries() {
        return new String[] { "main" };
    }

    @Override
    protected void onCreate(Bundle savedInstanceState) {
        super.onCreate(savedInstanceState);
        if (mLayout == null) return; // SDL no pudo arrancar (muestra su propio aviso)
        FrameLayout.LayoutParams full = new FrameLayout.LayoutParams(FrameLayout.LayoutParams.MATCH_PARENT, FrameLayout.LayoutParams.MATCH_PARENT);

        // menús
        pad = new FrameLayout(this);
        keys = new FrameLayout(this);
        keys.setVisibility(View.GONE);
        pad.addView(keys, new FrameLayout.LayoutParams(full));
        int s = dp(58), m = dp(14), c = dp(44), cm = dp(8);
        keyButton(keys, "▲", KeyEvent.KEYCODE_DPAD_UP, s, Gravity.BOTTOM | Gravity.START, m + s, m + 2 * s + c);
        keyButton(keys, "◀", KeyEvent.KEYCODE_DPAD_LEFT, s, Gravity.BOTTOM | Gravity.START, m, m + s + c);
        keyButton(keys, "▶", KeyEvent.KEYCODE_DPAD_RIGHT, s, Gravity.BOTTOM | Gravity.START, m + 2 * s, m + s + c);
        keyButton(keys, "▼", KeyEvent.KEYCODE_DPAD_DOWN, s, Gravity.BOTTOM | Gravity.START, m + s, m + c);
        keyButton(keys, "OK", KeyEvent.KEYCODE_ENTER, dp(70), Gravity.BOTTOM | Gravity.END, m, m + c + dp(8));
        // chicos, en las esquinas de abajo: volver y mostrar/ocultar las teclas
        keyButton(pad, "↩", KeyEvent.KEYCODE_ESCAPE, c, Gravity.BOTTOM | Gravity.END, cm, cm);
        TextView toggle = circle(pad, "✥", c, Gravity.BOTTOM | Gravity.START, cm, cm, 0);
        toggle.setOnClickListener(new View.OnClickListener() {
            @Override
            public void onClick(View v) { keys.setVisibility(keys.getVisibility() == View.VISIBLE ? View.GONE : View.VISIBLE); }
        });
        mLayout.addView(pad, new FrameLayout.LayoutParams(full));

        // partido
        matchPad = new FrameLayout(this);
        matchPad.setVisibility(View.GONE);
        // el joystick ocupa la mitad izquierda, salvo una franja arriba (marcador)
        FrameLayout.LayoutParams half = new FrameLayout.LayoutParams(getResources().getDisplayMetrics().widthPixels / 2, FrameLayout.LayoutParams.MATCH_PARENT);
        half.topMargin = dp(70);
        matchPad.addView(new Stick(), half);
        // como en FC Mobile: tiro grande abajo a la derecha, pase a su izquierda, pase al hueco arriba y sprint/habilidad más afuera
        action(dp(104), dp(18), dp(18), 0x66A0281E,
               "TIRO", "↑ picada\n↓ colocado", F_SHOT, swipes(new Swipe("PICADA", F_SPECIAL), new Swipe("COLOCADO", F_DRIBBLE),
                                                             new Swipe("AMAGUE", F_SHORTPASS), new Swipe("POTENTE", F_SWITCH, F_SPRINT)),
               "PRESIÓN", "mantené", F_PRESSURE, null);
        action(dp(82), dp(136), dp(10), 0,
               "PASE", "↑ alto", F_SHORTPASS, swipes(new Swipe("PASE ALTO", F_SPECIAL), null, null, null),
               "BARRIDA", "", F_SLIDING, null);
        action(dp(82), dp(28), dp(138), 0,
               "HUECO", "↑ picado", F_LONGPASS, swipes(new Swipe("PICADO", F_SPECIAL), null, null, null),
               "CAMBIAR", "↑ doble", F_SWITCH, swipes(new Swipe("DOBLE", F_TEAMPRESSURE), null, null, null));
        Swipe sideSkill = new Swipe("ELÁSTICA", F_SPECIAL, F_SHORTPASS);
        action(dp(74), dp(236), dp(16), 0,
               "SPRINT", "↕↔ habilidad", F_SPRINT, swipes(new Swipe("BICICLETA", F_SPECIAL, F_DRIBBLE), new Swipe("CROQUETA", F_SPECIAL, F_HIGHPASS), sideSkill, sideSkill),
               "SPRINT", "", F_SPRINT, null);
        spinButton = circle(matchPad, "EFECTO", dp(70), Gravity.BOTTOM | Gravity.END, dp(140), dp(118), 0x6620A0C8);
        spinButton.setTypeface(android.graphics.Typeface.DEFAULT_BOLD);
        spinButton.setVisibility(View.GONE);
        spinButton.setOnTouchListener(new View.OnTouchListener() {
            @Override
            public boolean onTouch(View v, MotionEvent e) {
                switch (e.getActionMasked()) {
                    case MotionEvent.ACTION_DOWN: v.setAlpha(1f); nativeButton(F_SELECT, true); return true;
                    case MotionEvent.ACTION_UP:
                    case MotionEvent.ACTION_CANCEL: v.setAlpha(0.75f); nativeButton(F_SELECT, false); return true;
                }
                return true;
            }
        });
        keyButton(matchPad, "II", KeyEvent.KEYCODE_ESCAPE, dp(46), Gravity.TOP | Gravity.END, dp(12), 0).setTranslationY(dp(10)); // pausa
        mLayout.addView(matchPad, new FrameLayout.LayoutParams(full));

        handler.post(poll);
    }

    // cada 100 ms: ¿hay que mostrar los controles del partido? ¿atacamos o defendemos?
    private final Runnable poll = new Runnable() {
        @Override
        public void run() {
            int mode = 0;
            try { mode = nativePadMode(); } catch (UnsatisfiedLinkError e) { return; }
            spinButton.setVisibility((mode & 8) != 0 ? View.VISIBLE : View.GONE);
            spinButton.setText((mode & 16) != 0 ? "APUNTAR" : "EFECTO");
            mode &= 7;
            if (mode != padMode) {
                boolean wasMatch = padMode == 1 || padMode == 2, isMatch = mode == 1 || mode == 2;
                pad.setTranslationY(mode == 3 ? -dp(64) : 0); // desde el banco: arriba de los recuadros de los jugadores
                padMode = mode;
                if (wasMatch != isMatch) {
                    releaseAll();
                    matchPad.setVisibility(isMatch ? View.VISIBLE : View.GONE);
                    pad.setVisibility(isMatch ? View.GONE : View.VISIBLE);
                }
                for (Action a : actions) showLabel(a, a.label[mode == 2 ? 1 : 0], a.hint[mode == 2 ? 1 : 0]);
            }
            handler.postDelayed(this, 100);
        }
    };

    private void releaseAll() {
        nativeStick(0, 0);
        for (Action a : actions) { for (int f : a.pressed) nativeButton(f, false); a.pressed.clear(); a.view.setAlpha(0.75f); a.view.setScaleX(1f); a.view.setScaleY(1f); }
        faceUp = false;
        nativeButton(F_DRIBBLE, false);
    }

    private int dp(int v) {
        return Math.round(v * getResources().getDisplayMetrics().density);
    }

    // botón redondo semitransparente
    private TextView circle(FrameLayout parent, String label, int size, int gravity, int side, int bottom, int fill) {
        TextView b = new TextView(this);
        b.setText(label);
        b.setTextColor(Color.WHITE);
        b.setTextSize(label.length() > 2 ? (size > dp(80) ? 15 : 12) : label.length() > 1 ? 16 : 20);
        b.setGravity(Gravity.CENTER);
        GradientDrawable bg = new GradientDrawable();
        bg.setShape(GradientDrawable.OVAL);
        bg.setColor(fill != 0 ? fill : 0x55000000);
        bg.setStroke(dp(2), 0x99E0B44C);
        b.setBackground(bg);
        b.setAlpha(0.75f);
        FrameLayout.LayoutParams lp = new FrameLayout.LayoutParams(size, size, gravity);
        if ((gravity & Gravity.END) == Gravity.END) lp.rightMargin = side; else lp.leftMargin = side;
        lp.bottomMargin = bottom;
        parent.addView(b, lp);
        return b;
    }

    // mientras se aprieta, manda la tecla al juego
    private TextView keyButton(FrameLayout parent, String label, final int keycode, int size, int gravity, int side, int bottom) {
        TextView b = circle(parent, label, size, gravity, side, bottom, 0);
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
        return b;
    }

    // nombre grande y, abajo, la ayuda de los gestos en letra chica
    private void showLabel(Action a, String label, String hint) {
        android.text.SpannableString s = new android.text.SpannableString(hint.isEmpty() ? label : label + "\n" + hint);
        if (!hint.isEmpty()) {
            s.setSpan(new android.text.style.RelativeSizeSpan(0.62f), label.length(), s.length(), 0);
            s.setSpan(new android.text.style.ForegroundColorSpan(0xFFE0B44C), label.length(), s.length(), 0);
        }
        a.view.setText(s);
    }

    private void press(Action a, int f) {
        if (f < 0 || a.pressed.contains(f)) return;
        nativeButton(f, true);
        a.pressed.add(f);
    }

    // botón de acción del partido, abajo a la derecha. Apoyar = la acción (mantener carga la potencia); deslizar sin soltar
    // agrega el gesto (se ve su nombre en el botón)
    private void action(int size, int right, int bottom, int fill, String aLabel, String aHint, int aMain, Swipe[] aSwipes,
                        String dLabel, String dHint, int dMain, Swipe[] dSwipes) {
        final Action a = new Action();
        a.label[0] = aLabel; a.hint[0] = aHint; a.main[0] = aMain; a.swipes[0] = aSwipes;
        a.label[1] = dLabel; a.hint[1] = dHint; a.main[1] = dMain; a.swipes[1] = dSwipes;
        a.view = circle(matchPad, aLabel, size, Gravity.BOTTOM | Gravity.END, right, bottom, fill);
        a.view.setTextSize(size > dp(90) ? 18 : 15);
        a.view.setTypeface(android.graphics.Typeface.DEFAULT_BOLD);
        showLabel(a, aLabel, aHint);
        a.view.setOnTouchListener(new View.OnTouchListener() {
            @Override
            public boolean onTouch(View v, MotionEvent e) {
                switch (e.getActionMasked()) {
                    case MotionEvent.ACTION_DOWN:
                        a.side = padMode == 2 ? 1 : 0;
                        a.x0 = e.getX(); a.y0 = e.getY(); a.swiped = false;
                        press(a, a.main[a.side]);
                        v.setAlpha(1f); v.setScaleX(1.1f); v.setScaleY(1.1f);
                        v.performHapticFeedback(android.view.HapticFeedbackConstants.VIRTUAL_KEY);
                        return true;
                    case MotionEvent.ACTION_MOVE: {
                        float dx = e.getX() - a.x0, dy = e.getY() - a.y0, min = dp(22);
                        if (a.swiped || dx * dx + dy * dy < min * min) return true;
                        a.swiped = true;
                        int dir = Math.abs(dy) > Math.abs(dx) ? (dy < 0 ? UP : DOWN) : (dx < 0 ? LEFT : RIGHT);
                        Swipe s = a.swipes[a.side] == null ? null : a.swipes[a.side][dir];
                        if (s == null) return true;
                        for (int f : s.funcs) press(a, f);
                        a.view.setText(s.label);
                        v.performHapticFeedback(android.view.HapticFeedbackConstants.VIRTUAL_KEY);
                        return true;
                    }
                    case MotionEvent.ACTION_UP:
                    case MotionEvent.ACTION_CANCEL: {
                        // se suelta un poco después: si el gesto y el soltar caen en el mismo ciclo del juego, el modificador
                        // tiene que verse con la acción todavía apretada
                        final java.util.ArrayList<Integer> release = new java.util.ArrayList<>(a.pressed);
                        a.pressed.clear();
                        handler.postDelayed(new Runnable() {
                            @Override
                            public void run() { for (int f : release) if (!anyPressed(f)) nativeButton(f, false); }
                        }, 60);
                        v.setAlpha(0.75f); v.setScaleX(1f); v.setScaleY(1f);
                        showLabel(a, a.label[padMode == 2 ? 1 : 0], a.hint[padMode == 2 ? 1 : 0]);
                        return true;
                    }
                }
                return true;
            }
        });
        actions.add(a);
    }

    // otro botón (o el stick) puede tener la misma función apretada: esa no se suelta
    private boolean anyPressed(int f) {
        for (Action a : actions) if (a.pressed.contains(f)) return true;
        return faceUp && f == F_DRIBBLE;
    }

    // joystick flotante: la mitad izquierda de la pantalla; donde se apoya el dedo aparece la base
    private class Stick extends View {
        private final android.graphics.Paint ring = new android.graphics.Paint(android.graphics.Paint.ANTI_ALIAS_FLAG), knob = new android.graphics.Paint(android.graphics.Paint.ANTI_ALIAS_FLAG);
        private float cx = -1, cy, kx, ky;
        private long lastUp;
        private final float radius = dp(56);

        Stick() {
            super(MainActivity.this);
            ring.setStyle(android.graphics.Paint.Style.STROKE);
            ring.setStrokeWidth(dp(3));
            ring.setColor(0x99E0B44C);
            knob.setColor(0x88FFFFFF);
        }

        @Override
        protected void onDraw(android.graphics.Canvas canvas) {
            float bx = cx >= 0 ? cx : dp(120), by = cx >= 0 ? cy : getHeight() - dp(110);
            ring.setAlpha(cx >= 0 ? 200 : 90);
            canvas.drawCircle(bx, by, radius, ring);
            canvas.drawCircle(cx >= 0 ? kx : bx, cx >= 0 ? ky : by, dp(26), knob);
        }

        @Override
        public boolean onTouchEvent(MotionEvent e) {
            switch (e.getActionMasked()) {
                case MotionEvent.ACTION_DOWN:
                    cx = e.getX(); cy = e.getY();
                    if (e.getEventTime() - lastUp < 300) { faceUp = true; nativeButton(F_DRIBBLE, true); }
                    // fall through
                case MotionEvent.ACTION_MOVE: {
                    float dx = e.getX() - cx, dy = e.getY() - cy, len = (float) Math.sqrt(dx * dx + dy * dy);
                    if (len > radius) { dx *= radius / len; dy *= radius / len; }
                    kx = cx + dx; ky = cy + dy;
                    nativeStick(dx / radius, -dy / radius);
                    invalidate();
                    return true;
                }
                case MotionEvent.ACTION_UP:
                case MotionEvent.ACTION_CANCEL:
                    cx = -1;
                    lastUp = e.getEventTime();
                    if (faceUp) { faceUp = false; if (!anyPressed(F_DRIBBLE)) nativeButton(F_DRIBBLE, false); }
                    nativeStick(0, 0);
                    invalidate();
                    return true;
            }
            return true;
        }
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

    @Override
    protected void onPause() {
        super.onPause();
        if (matchPad != null) releaseAll(); // que no quede un botón apretado al volver
    }
}
