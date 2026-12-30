package dev.samsara.menu;

import android.content.Context;
import android.graphics.PixelFormat;
import android.opengl.GLSurfaceView;
import android.opengl.EGL14;
import android.opengl.EGLDisplay;
import android.opengl.EGLSurface;
import android.content.res.Configuration;
import android.view.MotionEvent;
import java.io.File;
import java.util.function.IntConsumer;
import javax.microedition.khronos.egl.EGLConfig;
import javax.microedition.khronos.opengles.GL10;

final class MenuSurface extends GLSurfaceView implements GLSurfaceView.Renderer {
    private final TouchRouter touch;
    private final CaptureExclusionController capture;
    private final IntConsumer listener;
    private int width, height;
    private volatile ViewportGeometry viewport=new ViewportGeometry(0,0,1),renderedViewport;
    private final int[] eglWidth=new int[1],eglHeight=new int[1];
    private boolean ignoreTouchUntilDown=true;
    private ViewportGeometry loggedViewport;
    private int loggedBufferWidth,loggedBufferHeight;
    private long last;
    private boolean ready;
    private volatile MusicController music;
    private long musicLast;
    private volatile int state = 0;
    private volatile float[] quickAreas = new float[0],titleAreas=new float[0];
    private boolean quickGesture, quickMoved;
    private float quickStartX, quickStartY;

    MenuSurface(Context context, IntConsumer listener) {
        super(context);
        NativeBridge.ensureLoaded();
        music=new MusicController(context);
        this.listener = listener;
        touch = new TouchRouter(this);
        capture = new CaptureExclusionController(this, (status, error) -> {
            if (error != null) {
                android.util.Log.w("SamsaraCapture", "Capture exclusion " + status, error);
                android.widget.Toast.makeText(getContext(),
                        ((state & 1) != 0 ? "防录屏设置失败：" : "Capture exclusion unavailable: ")
                                + error.getClass().getSimpleName(), android.widget.Toast.LENGTH_LONG).show();
            } else android.util.Log.i("SamsaraCapture", "Capture exclusion " + status);
            listener.accept(state);
        });
        setEGLContextClientVersion(3);
        setEGLConfigChooser(8, 8, 8, 8, 0, 0);
        setZOrderOnTop(true);
        getHolder().setFormat(PixelFormat.TRANSLUCENT);
        setPreserveEGLContextOnPause(true);
        setRenderer(this);
    }
    @Override
    public void onSurfaceCreated(GL10 gl, EGLConfig config) {
        renderedViewport=null;quickAreas=new float[0];titleAreas=new float[0];
        File data = new File(getContext().getFilesDir(), "samsara-ui-v3");
        ready = (data.isDirectory() || data.mkdirs()) &&
                NativeBridge.create(getContext().getAssets(), data.getAbsolutePath());
        if (ready) NativeBridge.command(14);
        if (!ready)
            post(() -> listener.accept(-1));
        last = System.nanoTime();
    }
    @Override
    public void onSurfaceChanged(GL10 gl, int width, int height) {
        this.width = width;
        this.height = height;
    }
    @Override
    public void onDrawFrame(GL10 gl) {
        if (!ready)
            return;
        ViewportGeometry view=viewport;
        if(!view.valid())return;
        EGLDisplay display=EGL14.eglGetCurrentDisplay();EGLSurface surface=EGL14.eglGetCurrentSurface(EGL14.EGL_DRAW);
        int bufferWidth=width,bufferHeight=height;
        if(display!=EGL14.EGL_NO_DISPLAY&&surface!=EGL14.EGL_NO_SURFACE){
            if(EGL14.eglQuerySurface(display,surface,EGL14.EGL_WIDTH,eglWidth,0))bufferWidth=eglWidth[0];
            if(EGL14.eglQuerySurface(display,surface,EGL14.EGL_HEIGHT,eglHeight,0))bufferHeight=eglHeight[0];
        }
        if(bufferWidth<2||bufferHeight<2)return;
        if(renderedViewport!=view)NativeBridge.cancelInput();
        if(loggedViewport!=view||loggedBufferWidth!=bufferWidth||loggedBufferHeight!=bufferHeight){
            loggedViewport=view;loggedBufferWidth=bufferWidth;loggedBufferHeight=bufferHeight;
            android.util.Log.i("ZakoViewport","view="+view.width+"x"+view.height+" buffer="+bufferWidth+"x"+bufferHeight+" density="+view.density);
        }
        long now = System.nanoTime();
        MusicController controller=music;
        if(controller!=null&&now-musicLast>=100_000_000L){
            musicLast=now;MusicController.Snapshot song=controller.snapshot();
            NativeBridge.musicFeed(new String[]{song.title,song.artist,song.line,song.secondary,song.status},new int[]{(song.playing?1:0)|(song.loading?2:0)|(song.loggedIn?4:0),song.position,song.duration,song.coverVersion,song.karaoke?1:0,0},song.highlight,song.cover,song.tracks);
        }
        int flags = NativeBridge.frame(view.width, view.height, bufferWidth, bufferHeight, (now - last) * 1e-9f, view.density);
        LayoutFilePicker.poll();
        if(NativeBridge.layoutPickerRequested())LayoutFilePicker.open(getContext());
        if(controller!=null){int[] commands=NativeBridge.musicCommands();String query=NativeBridge.musicQuery();for(int i=0;i+1<commands.length;i+=2)controller.command(commands[i],commands[i+1],query);}
        int[] login=NativeBridge.gameAccounts(GameAccounts.status());
        GameAccounts.configure(login.length>0&&login[0]!=0,(flags&1)!=0);
        for(int i=1;i<login.length;i++)GameAccounts.command(getContext(),login[i],(flags&1)!=0);
        last = now;
        if(viewport==view){quickAreas=NativeBridge.quickRegions();titleAreas=NativeBridge.titleRegions();renderedViewport=view;}
        else {quickAreas=new float[0];titleAreas=new float[0];}
        if (flags != state) {
            state = flags;
            post(() -> {
                capture.request((flags & 64) != 0);
                listener.accept(flags);
            });
        }
    }
    private void updateViewport(){
        ViewportGeometry next=new ViewportGeometry(getWidth(),getHeight(),getResources().getDisplayMetrics().density);
        if(next.sameSize(viewport))return;
        viewport=next;quickAreas=new float[0];titleAreas=new float[0];quickGesture=quickMoved=false;ignoreTouchUntilDown=true;
        if(touch!=null)touch.cancel();
    }
    @Override protected void onSizeChanged(int w,int h,int oldw,int oldh){super.onSizeChanged(w,h,oldw,oldh);updateViewport();}
    @Override protected void onConfigurationChanged(Configuration configuration){super.onConfigurationChanged(configuration);updateViewport();}
    void pauseMusic(){MusicController controller=music;if(controller!=null)controller.pauseHost();}
    String captureStatus() { return capture.status(); }
    @Override protected void onAttachedToWindow() {
        super.onAttachedToWindow();
        if(music==null)music=new MusicController(getContext());
        capture.start();
        post(this::updateViewport);
    }
    @Override protected void onDetachedFromWindow() {
        capture.stop();
        MusicController controller=music;music=null;if(controller!=null)controller.close();
        super.onDetachedFromWindow();
    }
    void command(int id) { queueEvent(() -> NativeBridge.command(id)); }
    void search(String text) { queueEvent(() -> NativeBridge.search(text)); }
    void pointer(int action, float x, float y, float amount) {
        ViewportGeometry expected=viewport;
        queueEvent(() -> {if(expected==viewport&&expected==renderedViewport)NativeBridge.pointer(action,x,y,amount);});
    }
    private void quickTouch(int action,float x,float y,float dx,float dy){
        ViewportGeometry expected=viewport;
        queueEvent(()->{if(expected==viewport&&expected==renderedViewport)NativeBridge.quickTouch(action,x,y,dx,dy);});
    }
    int stateFlags() { return state; }
    boolean editing() { return (state & 4) != 0; }
    boolean isTitle(float x, float y) {
        if(viewport!=renderedViewport)return false;
        float[] regions=titleAreas;
        for(int i=0;i+3<regions.length;i+=4)if(x>=regions[i]&&x<regions[i]+regions[i+2]&&y>=regions[i+1]&&y<regions[i+1]+regions[i+3])return true;
        return false;
    }
    boolean visibleMenu() { return (state & 6) != 0; }
    @Override
    public boolean onTouchEvent(MotionEvent e) {
        int action = e.getActionMasked();
        if(viewport!=renderedViewport||!viewport.valid())return false;
        if(action==MotionEvent.ACTION_DOWN)ignoreTouchUntilDown=false;
        else if(ignoreTouchUntilDown)return false;
        if (action == MotionEvent.ACTION_DOWN) {
            quickGesture = quickMoved = false;
            float[] areas = quickAreas;
            for (int i = 0; i + 3 < areas.length; i += 4) {
                if (e.getX() >= areas[i] && e.getX() < areas[i] + areas[i + 2]
                        && e.getY() >= areas[i + 1] && e.getY() < areas[i + 1] + areas[i + 3]) {
                    quickGesture = true;
                    quickStartX = e.getX(); quickStartY = e.getY();
                    float startX = quickStartX, startY = quickStartY;
                    quickTouch(0,startX,startY,0,0);
                    break;
                }
            }
        }
        if (quickGesture) {
            float dx = e.getX() - quickStartX, dy = e.getY() - quickStartY;
            int slop = android.view.ViewConfiguration.get(getContext()).getScaledTouchSlop();
            if (action == MotionEvent.ACTION_MOVE && (quickMoved || Math.hypot(dx, dy) > slop)) {
                quickMoved = true;
                quickTouch(1,0,0,dx,dy);
            } else if (action == MotionEvent.ACTION_UP || action == MotionEvent.ACTION_CANCEL) {
                int command = action == MotionEvent.ACTION_UP ? 2 : 3;
                quickTouch(command,0,0,dx,dy);
                quickGesture = false;
            }
            return true;
        }
        if (!visibleMenu()) return false;
        return touch.accept(e);
    }
    @Override
    public boolean onGenericMotionEvent(MotionEvent e) {
        if (!visibleMenu()) return false;
        if (e.getAction() != MotionEvent.ACTION_SCROLL)
            return super.onGenericMotionEvent(e);
        pointer(4, e.getX(), e.getY(), e.getAxisValue(MotionEvent.AXIS_VSCROLL));
        return true;
    }
}










