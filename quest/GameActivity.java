package com.ut2004.android;

import android.content.Context;
import android.os.Bundle;
import android.util.Log;
import android.view.KeyEvent;
import android.view.MotionEvent;
import android.view.Surface;
import android.view.SurfaceHolder;
import java.io.File;
import java.io.FileOutputStream;
import java.io.InputStream;
import org.libsdl.app.SDLActivity;
import org.libsdl.app.SDLSurface;

public final class GameActivity extends SDLActivity {
    static { System.loadLibrary("ut2004_android_bridge"); System.loadLibrary("screen"); }
    private static native boolean nativePrepareProcess(String root, String home);
    private static native void nativeTouchAxis(int axis, float value);
    private static native void nativeTouchButton(int button, boolean pressed);
    private static native void nativeGyroLook(float yaw, float pitch);
    private static native boolean nativeIsMenuVisible();
    private static native boolean nativeInMatch();
    private static native float nativeGetFps();
    private native void runScreen();
    private native void stopScreen();

    @Override protected String[] getLibraries() { return new String[]{"SDL2","UT2004"}; }
    @Override protected String[] getArguments() {
        // An option as argv[1] selects the configured local map. No travel URL or match options.
        return new String[]{"-ini:System:[URL]:LocalMap=NoIntro.ut2","CPUSPEED=3000",
            "-ini:System:[Engine.Engine]:FrameRateCap=72",
            "-ini:System:[SDL2Drv.SDL2Client]:WindowedViewportX=1920",
            "-ini:System:[SDL2Drv.SDL2Client]:WindowedViewportY=1080"};
    }
    private final class Screen extends SDLSurface {
        volatile Surface output;
        boolean ready, bound;
        Screen(Context c) { super(c); }
        @Override public Surface getNativeSurface() { return output; }
        @Override public void surfaceCreated(SurfaceHolder holder) { ready=true; bind(); }
        @Override public void surfaceChanged(SurfaceHolder holder,int format,int w,int h) { bind(); }
        void bind() {
            if (!ready || output==null || bound) return;
            bound=true;
            super.surfaceCreated(getHolder());
            super.surfaceChanged(getHolder(),android.graphics.PixelFormat.RGBA_8888,1920,1080);
        }
        @Override public void surfaceDestroyed(SurfaceHolder holder) {
            ready=false;
            if (bound) super.surfaceDestroyed(holder);
            bound=false;
        }
    }
    @Override protected SDLSurface createSDLSurface(Context c) { return new Screen(c); }
    private void screenReady(Surface output) {
        runOnUiThread(() -> {
            if (isDestroyed() || isFinishing()) return;
            Screen screen=(Screen)mSurface;
            screen.output=output;
            screen.bind();
        });
    }
    @Override protected void onCreate(Bundle state) {
        File root=new File(getExternalFilesDir(null),"UT2004");
        new File(root,"System").mkdirs();
        if (!new File(root,"Maps/NoIntro.ut2").canRead() || !new File(root,"Maps/Entry.ut2").canRead()
                || !new File(root,"System/GUI2K4.u").canRead() || !new File(root,"System/XGame.u").canRead()) {
            super.onCreate(state);
            Log.w("UTScreen","Prepared data directories at "+root);
            android.widget.Toast.makeText(this,"Install UT2004 game data first",android.widget.Toast.LENGTH_LONG).show();
            finish();
            return;
        }
        // Campaign profiles use ../Saves/SP_*.uvx, separate from the engine's Save/ directory.
        File saves=new File(root,"Saves");
        if(!saves.isDirectory() && !saves.mkdirs())Log.w("UT2004","Could not prepare campaign saves");
        try {
            for(String name:new String[]{"Default.ini","DefUser.ini"}) {
                File dst=new File(root,"System/"+name);
                if (dst.isFile()) continue;
                try (InputStream in=getAssets().open("system/"+name); FileOutputStream out=new FileOutputStream(dst)) {
                    byte[] buf=new byte[16384];
                    for(int n;(n=in.read(buf))>0;) out.write(buf,0,n);
                }
            }
        } catch(Exception e) { throw new IllegalStateException(e); }
        if(!nativePrepareProcess(root.getPath(),new File(getFilesDir(),"home").getPath()))
            throw new IllegalStateException("Cannot prepare "+root);
        super.onCreate(state);
        new Thread(this::runScreen,"QuestScreen").start();
    }
    @Override protected void onDestroy() { super.onDestroy(); stopScreen(); }

    private int last, frames, observed;
    private int blocked,previous;
    private boolean inMenu;
    private static float axis(float v) { return Math.copySign(Math.max(0f,Math.abs(v)-0.16f)/0.84f,v); }
    private void key(int code,boolean down) { if(down) onNativeKeyDown(code); else onNativeKeyUp(code); }
    // Called on the XR thread. The engine consumes queued edges and atomic axes on its own thread.
    private void controls(float lx,float ly,float rx,float ry,int bits,float dt,float px,float py) {
        boolean menu=nativeIsMenuVisible();
        nativeTouchAxis(0,menu?0:axis(lx));
        nativeTouchAxis(1,menu?0:-axis(ly));
        float x=axis(rx), y=axis(ry);
        if(inMenu!=menu) { blocked|=previous; inMenu=menu; }
        previous=bits;
        boolean valid=px>=0 && py>=0;
        if(menu && !valid) blocked|=bits&(1|2|4|16|128);
        blocked&=bits;
        bits&=~blocked;
        if(menu){
            if(valid) onNativeMouse(0,MotionEvent.ACTION_MOVE,px,py,false);
            if((bits&4)!=0)bits|=1;
            if((bits&8)!=0)bits|=32;
            bits&=~(4|8);
        } else if(x!=0 || y!=0) nativeGyroLook(x*Math.abs(x)*225*dt,y*Math.abs(y)*155*dt);
        int active=bits | (lx*lx+ly*ly>0.09f?512:0) | (rx*rx+ry*ry>0.09f?1024:0);
        if ((active&~observed)!=0) {
            observed|=active;
            Log.i("UTScreen","Touch controls observed since launch: "+Integer.toHexString(observed));
        }
        int changed=last^bits;
        for(int i=0;i<6;i++) if((changed&(1<<i))!=0) nativeTouchButton(i,(bits&(1<<i))!=0);
        if((changed&64)!=0) key(KeyEvent.KEYCODE_E,(bits&64)!=0);
        if((changed&bits&128)!=0) onNativeMouse(0,MotionEvent.ACTION_SCROLL,0,1,false);
        if((changed&256)!=0) key(KeyEvent.KEYCODE_F1,(bits&256)!=0);
        last=bits;
        if(++frames%360==0) Log.i("UTScreen","match="+nativeInMatch()+" menu="+menu+" fps="+nativeGetFps());
    }
}
