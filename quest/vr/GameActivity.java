package com.ut2004.android;

import android.content.Context;
import android.os.Bundle;
import android.util.Log;
import android.view.KeyEvent;
import android.text.Editable;
import android.text.InputFilter;
import android.text.InputType;
import android.text.TextWatcher;
import android.view.WindowInsets;
import android.view.inputmethod.EditorInfo;
import android.view.inputmethod.InputMethodManager;
import android.widget.EditText;
import android.view.MotionEvent;
import android.view.Surface;
import android.view.SurfaceHolder;
import java.io.File;
import java.io.FileOutputStream;
import java.io.InputStream;
import org.libsdl.app.SDLActivity;
import org.libsdl.app.SDLSurface;

public final class GameActivity extends SDLActivity {
    private static final int EYE_WIDTH=1680, EYE_HEIGHT=1760;
    static { System.loadLibrary("ut2004_android_bridge"); System.loadLibrary("screen"); }
    private static native boolean nativePrepareProcess(String root, String home);
    private static native void nativeTouchAxis(int axis, float value);
    private static native void nativeTouchButton(int button, boolean pressed);
    private static native void nativeGyroLook(float yaw, float pitch);
    private static native boolean nativeIsMenuVisible();
    private static native boolean nativeInMatch();
    private static native float nativeGetFps();
    private native void runScreen(int options,String[] itinerary,int windows,String cacheDir,
                                  int smooth,int angle,int speed,int hz);
    private String initialMap;
    private native void stopScreen();

    @Override protected String[] getLibraries() { return new String[]{"SDL2","UT2004"}; }
    // Only the private benchmark APK accepts ADB overrides. In the shipping
    // build javac removes both the map-selection code and the test options.
    private static final boolean BENCHMARK=false;
    private static final int XR_PRESENT=1, DIRECT=2, VBO=4, FILTER_4X=8, SUSTAINED=16, XR_PACED=32,
            MULTIVIEW=64, SHARED_LIGHTS=128, THREAD_HINT=256, STREAM_BUFFERS=512, PROGRAM_CACHE=1024,
            DETAIL_HIGH=2048, TARGET_60=4096, NO_DETAIL_LAYER=8192, CULL_DETAILS=16384, INDEX_POOL=32768;
    private static final int DEFAULT_OPTIONS=XR_PRESENT|DIRECT|VBO|SUSTAINED|XR_PACED|
            MULTIVIEW|SHARED_LIGHTS|THREAD_HINT|STREAM_BUFFERS|PROGRAM_CACHE|CULL_DETAILS|INDEX_POOL;
    private int options=DEFAULT_OPTIONS;
    @Override protected String[] getArguments() {
        java.util.ArrayList<String> args=new java.util.ArrayList<>();
        if(BENCHMARK){
            if(initialMap!=null){
                args.add(initialMap);
                args.add("VRSEED="+getIntent().getIntExtra("seed",2004));
                // Use Onslaught's automatic spawn selection in unattended matches.
                // A restart after death otherwise waits on the tactical map.
                args.add("-ini:User:[Onslaught.ONSPlayerReplicationInfo]:ShowMapOnDeath=MAP_Never");
            }
            args.add("INI=VRTest.ini");
            args.add("USERINI=VRTestUser.ini");
        }
        args.add("-ini:System:[URL]:LocalMap=NoIntro.ut2");
        args.add("CPUSPEED=3000");
        if(BENCHMARK)args.add("-ini:System:[Engine.Engine]:FrameRateCap="+((options&XR_PACED)!=0?0:72));
        args.add("-ini:System:[SDL2Drv.SDL2Client]:WindowedViewportX="+EYE_WIDTH);
        args.add("-ini:System:[SDL2Drv.SDL2Client]:WindowedViewportY="+EYE_HEIGHT);
        String renderer="-ini:System:[GL4ESDrv.GL4ESRenderDevice]:";
        args.add(renderer+"UpscaleMode=0");
        // Explicitly override both sides of a comparison. UE saves the test INI on travel.
        args.add(renderer+"UseVBO="+((options&VBO)!=0?"True":"False"));
        args.add(renderer+"LevelOfAnisotropy="+((options&FILTER_4X)!=0?"4.0":"16.0"));
        if(BENCHMARK){
            args.add(renderer+"SuperHighDetailActors="+((options&DETAIL_HIGH)!=0?"False":"True"));
            args.add(renderer+"DetailTextures="+((options&NO_DETAIL_LAYER)!=0?"False":"True"));
            args.add("-ini:System:[SDL2Drv.SDL2Client]:MinDesiredFrameRate="+((options&TARGET_60)!=0?"60":"35"));
        }
        return args.toArray(new String[0]);
    }
    @Override protected SDLSurface createSDLSurface(Context c) {
        SDLSurface s=new SDLSurface(c);
        // Maximum backing extent for the two independent XR viewport sizes.
        s.getHolder().setFixedSize(1920,EYE_HEIGHT);
        return s;
    }
    @Override protected void onCreate(Bundle state) {
        File root=new File(getExternalFilesDir(null),"UT2004");
        new File(root,"System").mkdirs();
        if (!new File(root,"Maps/NoIntro.ut2").canRead() || !new File(root,"Maps/Entry.ut2").canRead()
                || !new File(root,"System/GUI2K4.u").canRead() || !new File(root,"System/XGame.u").canRead()) {
            super.onCreate(state);
            Log.w("UTStereo","Prepared data directories at "+root);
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
        String[] itinerary=null;
        int windows=0;
        if(BENCHMARK){
            options=getIntent().getIntExtra("options",DEFAULT_OPTIONS)&65535;
            if(getIntent().getBooleanExtra("move",false))options|=65536;
            String requested=getIntent().getStringExtra("arena");
            java.util.ArrayList<String> urls=new java.util.ArrayList<>();
            if(requested!=null)for(String map:requested.split(",")){
                if(!map.matches("(DM|CTF|AS|BR|DOM|ONS)-[a-zA-Z0-9_-]{1,80}") || urls.size()>=16)break;
                String mode;
                switch(map.substring(0,map.indexOf('-'))){
                    case "CTF": mode="XGame.xCTFGame"; break;
                    case "AS": mode="UT2k4Assault.ASGameInfo"; break;
                    case "BR": mode="XGame.xBombingRun"; break;
                    case "DOM": mode="XGame.xDoubleDom"; break;
                    case "ONS": mode="Onslaught.ONSOnslaughtGame"; break;
                    default: mode="XGame.xDeathMatch"; break;
                }
                int bots=Math.min(15,Math.max(0,getIntent().getIntExtra("bots",5)));
                urls.add(map+"?Game="+mode+"?bAutoNumBots=False?NumBots="+bots+
                    "?GameDifficulty=3.0?bPlayerMustBeReady=False?QuickStart=True?GoalScore=0?TimeLimit=20");
                Log.i("UTStereo","Benchmark arena="+map+" bots="+bots+" options="+options);
            }
            if(!urls.isEmpty()){
                if(getIntent().getBooleanExtra("combat",false))options|=131072;
                initialMap=urls.get(0);
                itinerary=urls.toArray(new String[0]);
                windows=Math.max(1,getIntent().getIntExtra("windows",6));
            }
        }
        String programs=null;
        if((options&PROGRAM_CACHE)!=0){
            File dir=new File(getCacheDir(),"ut-gl-v1");
            if(dir.isDirectory() || dir.mkdirs())programs=dir.getPath();
        }
        android.content.SharedPreferences prefs=getPreferences(MODE_PRIVATE);
        runScreen(options,itinerary,windows,programs,prefs.getBoolean("smoothTurn",false)?1:0,
                prefs.getInt("snapAngle",30),prefs.getInt("turnSpeed",90),BENCHMARK?72:prefs.getInt("refreshHz",72));
        super.onCreate(state);
    }
    private static native void editorChanged(int id,String value,boolean done);
    private EditText editor;
    private int editorId;

    private void closeEditor() {
        if(editor==null)return;
        EditText old=editor;
        editor=null;
        editorChanged(editorId,null,true);
        getSystemService(InputMethodManager.class).hideSoftInputFromWindow(old.getWindowToken(),0);
        mLayout.removeView(old);
        mSurface.requestFocus();
    }

    // Called from the engine thread after the menu handles a left click.
    private void showEditor(int id,String value,int flags,int caret) {
        runOnUiThread(()->{
            if(isFinishing() || isDestroyed())return;
            closeEditor();
            if(id==0)return;
            editorId=id;
            EditText field=new EditText(this) {
                @Override public boolean onKeyPreIme(int key,KeyEvent event) {
                    if(key==KeyEvent.KEYCODE_BACK && editor==this){
                        if(event.getAction()==KeyEvent.ACTION_UP)closeEditor();
                        return true;
                    }
                    return super.onKeyPreIme(key,event);
                }
            };
            editor=field;
            // The stock game draws the field. This view supplies Android's InputConnection.
            field.setAlpha(0);
            field.setSingleLine(true);
            int type=InputType.TYPE_CLASS_TEXT|InputType.TYPE_TEXT_FLAG_NO_SUGGESTIONS;
            if((flags&1)!=0)type|=InputType.TYPE_TEXT_VARIATION_PASSWORD;
            else if((flags&6)!=0){
                type=InputType.TYPE_CLASS_NUMBER;
                if((flags&4)!=0)type|=InputType.TYPE_NUMBER_FLAG_DECIMAL;
                if((flags&8)!=0)type|=InputType.TYPE_NUMBER_FLAG_SIGNED;
            }
            field.setInputType(type);
            field.setImeOptions(EditorInfo.IME_ACTION_DONE|EditorInfo.IME_FLAG_NO_EXTRACT_UI|
                    EditorInfo.IME_FLAG_NO_PERSONALIZED_LEARNING);
            field.setImportantForAutofill(android.view.View.IMPORTANT_FOR_AUTOFILL_NO);
            field.setFilters(new InputFilter[]{new InputFilter.LengthFilter(4096)});
            field.setText(value);
            if(caret<0)field.selectAll();
            else field.setSelection(Math.min(caret,field.length()));
            field.addTextChangedListener(new TextWatcher(){
                public void beforeTextChanged(CharSequence s,int start,int count,int after){}
                public void onTextChanged(CharSequence s,int start,int before,int count){}
                public void afterTextChanged(Editable text){
                    if(editor==field)editorChanged(id,text.toString(),false);
                }
            });
            field.setOnEditorActionListener((view,action,event)->{
                if(editor==field)closeEditor();
                return true;
            });
            if(android.os.Build.VERSION.SDK_INT>=30){
                field.setOnApplyWindowInsetsListener(new android.view.View.OnApplyWindowInsetsListener(){
                    boolean shown;
                    public WindowInsets onApplyWindowInsets(android.view.View v,WindowInsets insets){
                        boolean visible=insets.isVisible(WindowInsets.Type.ime());
                        if(shown && !visible)field.post(()->{if(editor==field)closeEditor();});
                        shown=visible;
                        return insets;
                    }
                });
            }
            mLayout.addView(field,1,1);
            field.requestFocus();
            field.post(()->{
                if(editor!=field)return;
                boolean requested=getSystemService(InputMethodManager.class).showSoftInput(field,0);
                Log.i("UTStereo","Menu keyboard requested="+requested);
                if(!requested)closeEditor();
            });
        });
    }
    @Override protected void onDestroy() { closeEditor(); super.onDestroy(); stopScreen(); }

    private int last, frames, observed;
    private static float axis(float v) { return Math.copySign(Math.max(0f,Math.abs(v)-0.16f)/0.84f,v); }
    private void key(int code,boolean down) { if(down) onNativeKeyDown(code); else onNativeKeyUp(code); }
    private void saveOptions(int smooth,int angle,int speed,int hz) {
        if(BENCHMARK)return;
        getPreferences(MODE_PRIVATE).edit().putBoolean("smoothTurn",smooth!=0)
            .putInt("snapAngle",angle).putInt("turnSpeed",speed).putInt("refreshHz",hz).apply();
    }
    // Called on the XR thread. The engine consumes queued edges and atomic axes on its own thread.
    private void controls(float lx,float ly,int bits) {
        boolean menu=nativeIsMenuVisible();
        nativeTouchAxis(0,menu?0:axis(lx));
        nativeTouchAxis(1,menu?0:-axis(ly));
        // The engine uses the absolute LOCAL-space Touch intersection for menus.
        int active=bits | (lx*lx+ly*ly>0.09f?512:0);
        if ((active&~observed)!=0) {
            observed|=active;
            Log.i("UTStereo","Touch controls observed since launch: "+Integer.toHexString(observed));
        }
        int changed=last^bits;
        for(int i=0;i<6;i++) if((changed&(1<<i))!=0) nativeTouchButton(i,(bits&(1<<i))!=0);
        if((changed&256)!=0) key(KeyEvent.KEYCODE_E,(bits&256)!=0);
        if((changed&bits&64)!=0 && !menu) {
            key(KeyEvent.KEYCODE_F1,true);
            key(KeyEvent.KEYCODE_F1,false);
        }
        if((changed&bits&128)!=0) onNativeMouse(0,MotionEvent.ACTION_SCROLL,0,1,false);
        last=bits;
        if(++frames%360==0) Log.i("UTStereo","match="+nativeInMatch()+" menu="+menu+" fps="+nativeGetFps());
    }
}
