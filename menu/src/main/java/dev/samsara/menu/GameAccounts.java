package dev.samsara.menu;

import android.app.Activity;
import android.app.AlertDialog;
import android.app.Application;
import android.content.Context;
import android.content.ContextWrapper;
import android.graphics.Bitmap;
import android.graphics.Color;
import android.graphics.drawable.GradientDrawable;
import android.os.Handler;
import android.os.Looper;
import android.os.SystemClock;
import android.view.Gravity;
import android.view.View;
import android.view.ViewGroup;
import android.widget.Button;
import android.widget.EditText;
import android.widget.FrameLayout;
import android.widget.ImageView;
import android.widget.LinearLayout;
import android.widget.TextView;
import android.widget.Toast;
import com.google.zxing.BarcodeFormat;
import com.google.zxing.qrcode.QRCodeWriter;
import com.google.zxing.common.BitMatrix;
import java.lang.ref.WeakReference;
import java.lang.reflect.Method;
import java.lang.reflect.Proxy;
import java.net.HttpURLConnection;
import java.net.URI;
import java.nio.charset.StandardCharsets;
import java.io.ByteArrayOutputStream;
import java.io.InputStream;
import java.io.OutputStream;
import java.util.HashMap;
import java.util.Map;
import java.util.HashSet;
import java.util.Set;
import java.util.concurrent.ExecutorService;
import java.util.concurrent.Executors;
import java.util.concurrent.Future;
import java.util.function.Consumer;
import org.json.JSONArray;
import org.json.JSONObject;

public final class GameAccounts {
    public interface Hooks {void after(Method method,Consumer<Object> observer) throws Throwable;}
    private static final String MANAGER="com.miHoYo.sdk.platform.module.login.LoginManager";
    private static final String PASSPORT="com.mihoyo.platform.account.sdk.login.LoginManager";
    private static final String ACCOUNT="com.mihoyo.platform.account.sdk.bean.Account";
    private static final String CALLBACK="com.mihoyo.platform.account.sdk.callback.ILoginCallback";
    private static final Handler MAIN=new Handler(Looper.getMainLooper());
    private static final ExecutorService WORK=Executors.newSingleThreadExecutor(r->{Thread t=new Thread(r,"zako-game-login");t.setDaemon(true);return t;});
    private static Application app;
    private static ClassLoader loader;
    private static Object manager;
    private static boolean installed,pending;
    private static volatile boolean zh;
    private static volatile boolean autoSave=true;
    static void configure(boolean save,boolean chinese){autoSave=save;if(zh!=chinese){zh=chinese;MAIN.post(()->{removeEntry();updateEntry();});}}
    private static WeakReference<Activity> foreground=new WeakReference<>(null);
    private static LinearLayout entry;
    private static AlertDialog accountsDialog;
    private static volatile Session session;
    private static volatile String status="Open the game's account login screen";
    private static GameAccountStore store;
    private static String label(String en,String cn){return zh?cn:en;}
    public static void install(Application application,Hooks hooks){
        if(installed||!(application.getPackageName().equals("com.miHoYo.Yuanshen")||application.getPackageName().equals("com.miHoYo.Yuanshen.xiyu")))return;
        app=application;loader=app.getClassLoader();
        try{
            Class<?> type=type(MANAGER);type.getMethod("getCallback");type.getMethod("autoLogin");type.getField("logining");
            Set<Method> methods=new HashSet<>();for(Method m:type.getMethods())methods.add(m);for(Method m:type.getDeclaredMethods())methods.add(m);
            for(Method method:methods){
                String name=method.getName();
                if(name.equals("login")||name.equals("phoneLogin")||name.equals("accountLogin")||name.equals("showLoginUI")||name.equals("reShowLoginUI")||name.equals("showLoginHomePage")||name.equals("setCallback"))
                    hooks.after(method,owner->MAIN.post(()->observe(owner)));
                else if(name.equals("loginResult")||name.equals("loginFailed")||name.equals("loginCancel"))
                    hooks.after(method,owner->MAIN.post(()->finished(owner)));
            }
            installed=true;status="Game QR login ready";
        }catch(Throwable error){status="Game login SDK not supported";}
    }
    public static void resumed(Activity activity){MAIN.post(()->{if(foreground.get()!=activity)removeEntry();foreground=new WeakReference<>(activity);updateEntry();});}
    public static void paused(Activity activity){MAIN.post(()->{if(foreground.get()==activity){removeEntry();foreground.clear();}if(accountsDialog!=null){accountsDialog.dismiss();accountsDialog=null;}});}
    public static void destroyed(Activity activity){MAIN.post(()->{Session s=session;if(s!=null&&s.activity.get()==activity)s.close();});}
    static String status(){return status;}
    static void command(Context context,int command,boolean chinese){MAIN.post(()->{
        zh=chinese;Activity activity=activity(context);if(!live(activity))return;
        if(command==1)openQr(activity);else if(command==2)accounts(activity);
    });}
    private static Activity activity(Context context){
        while(context instanceof ContextWrapper){if(context instanceof Activity)return (Activity)context;Context next=((ContextWrapper)context).getBaseContext();if(next==context)break;context=next;}
        return context instanceof Activity?(Activity)context:foreground.get();
    }
    private static boolean live(Activity activity){return activity!=null&&!activity.isFinishing()&&!activity.isDestroyed();}
    private static Class<?> type(String name) throws Exception{return Class.forName(name,false,loader);}
    private static Object instance(String name) throws Exception{return type(name).getField("INSTANCE").get(null);}
    private static Object get(Object value,String method) throws Exception{return value.getClass().getMethod(method).invoke(value);}
    private static Object callback() throws Exception{return manager==null?null:get(manager,"getCallback");}
    private static void observe(Object owner){
        try{manager=owner;pending=callback()!=null&&owner.getClass().getField("logining").getBoolean(owner);
            Session current=session;if(current!=null&&(!pending||current.owner!=owner||current.originalCallback!=callback()))current.close();
        }catch(Exception e){pending=false;}
        updateEntry();
    }
    private static void finished(Object owner){
        if(owner!=manager)return;pending=false;Session current=session;if(current!=null)current.close();removeEntry();
    }
    private static void removeEntry(){if(entry!=null&&entry.getParent() instanceof ViewGroup)((ViewGroup)entry.getParent()).removeView(entry);entry=null;}
    private static int dp(Context c,int value){return Math.round(value*c.getResources().getDisplayMetrics().density);}
    private static Button button(Activity activity,String text,Runnable click){
        Button button=new Button(activity);button.setText(text);button.setTextSize(12);button.setTextColor(Color.WHITE);button.setAllCaps(false);button.setMinHeight(0);button.setMinimumHeight(0);
        GradientDrawable background=new GradientDrawable();background.setColor(0xee292b36);background.setCornerRadius(dp(activity,17));button.setBackground(background);button.setPadding(dp(activity,12),0,dp(activity,12),0);button.setOnClickListener(v->click.run());return button;
    }
    private static void updateEntry(){
        Activity a=foreground.get();if(!pending||!live(a)||session!=null){removeEntry();return;}if(entry!=null)return;
        View decor=a.getWindow().getDecorView();if(!(decor instanceof ViewGroup))return;
        entry=new LinearLayout(a);entry.setOrientation(LinearLayout.HORIZONTAL);
        entry.addView(button(a,label("QR login","扫码登录"),()->openQr(a)),new LinearLayout.LayoutParams(-2,dp(a,34)));
        LinearLayout.LayoutParams second=new LinearLayout.LayoutParams(-2,dp(a,34));second.leftMargin=dp(a,6);
        entry.addView(button(a,label("Accounts","存号"),()->accounts(a)),second);entry.setElevation(dp(a,12));
        FrameLayout.LayoutParams layout=new FrameLayout.LayoutParams(-2,dp(a,34),Gravity.START|Gravity.BOTTOM);layout.setMargins(dp(a,14),0,0,dp(a,14));((ViewGroup)decor).addView(entry,layout);
    }
    private static void message(Activity a,String text){status=text;if(live(a))Toast.makeText(a,text,Toast.LENGTH_LONG).show();}
    private static GameAccountStore store() throws Exception{if(store==null)store=new GameAccountStore(app);return store;}
    private static boolean loginReady(Activity a){
        try{if(installed&&pending&&manager!=null&&callback()!=null&&manager.getClass().getField("logining").getBoolean(manager))return true;}catch(Exception ignored){}
        message(a,label("Return to the game's account login screen first.","请先返回原神账号登录界面。"));return false;
    }
    private static void openQr(Activity a){
        if(session!=null){if(session.dialog!=null)session.dialog.show();return;}
        if(!loginReady(a))return;
        try{Session s=new Session(a,new Sdk());session=s;updateEntry();s.show();s.refresh();}
        catch(Exception e){if(session!=null)session.close();message(a,label("Game login SDK is not ready or unsupported.","原神登录 SDK 尚未就绪或当前版本不支持。"));}
    }
    private static void accounts(Activity a){
        if(accountsDialog!=null){accountsDialog.show();return;}
        status="Loading saved accounts";
        WORK.execute(()->{try{JSONArray items=store().list();MAIN.post(()->{
            if(!live(a))return;String[] names=new String[items.length()+1];
            for(int i=0;i<items.length();i++){JSONObject item=items.optJSONObject(i);names[i]=item.optString("label")+"  ·  "+item.optString("aid");}
            names[items.length()]=label("+ Scan another account","+ 扫码添加账号");
            accountsDialog=new AlertDialog.Builder(a).setTitle(label("Saved game accounts","原神存号"))
                .setItems(names,(dialog,index)->{if(index==items.length())openQr(a);else accountMenu(a,items.optJSONObject(index));})
                .setNegativeButton(android.R.string.cancel,null).create();accountsDialog.setOnDismissListener(d->accountsDialog=null);accountsDialog.show();
            status="Saved accounts: "+items.length();
        });}catch(Exception e){MAIN.post(()->message(a,label("Cannot read encrypted accounts. Existing data was retained.","无法读取加密存号，已保留原数据。")));}});
    }
    private static void accountMenu(Activity a,JSONObject item){
        String aid=item.optString("aid");new AlertDialog.Builder(a).setTitle(item.optString("label"))
            .setItems(new String[]{label("Log in","登录此账号"),label("Rename","修改备注"),label("Delete saved account","删除存号")},(dialog,index)->{
                if(index==0)restore(a,aid);
                if(index==1){EditText input=new EditText(a);input.setSingleLine();input.setText(item.optString("label"));new AlertDialog.Builder(a).setTitle(label("Account label","账号备注")).setView(input)
                    .setPositiveButton(android.R.string.ok,(d,w)->WORK.execute(()->{try{store().rename(aid,input.getText().toString());MAIN.post(()->accounts(a));}catch(Exception e){MAIN.post(()->message(a,label("Could not update account label","修改备注失败")));}})).setNegativeButton(android.R.string.cancel,null).show();}
                if(index==2)new AlertDialog.Builder(a).setMessage(label("Delete this saved login?","删除这个账号的本地存号？"))
                    .setPositiveButton(android.R.string.ok,(d,w)->WORK.execute(()->{try{store().delete(aid);MAIN.post(()->accounts(a));}catch(Exception e){MAIN.post(()->message(a,label("Could not delete account","删除存号失败")));}})).setNegativeButton(android.R.string.cancel,null).show();
            }).setNegativeButton(android.R.string.cancel,null).show();
    }
    private static void restore(Activity a,String aid){
        if(!loginReady(a)||session!=null)return;
        try{
            Session s=new Session(a,new Sdk());session=s;updateEntry();s.show();s.setStatus(label("Reading saved login…","正在读取存号…"));int attempt=++s.generation;
            WORK.execute(()->{try{JSONObject archive=store().get(aid);GameLoginProtocol.Credential credential=GameLoginProtocol.stored(archive,s.sdk.appId,s.sdk.client);
                MAIN.post(()->{if(s.current(attempt)){s.archive=archive;s.verify(attempt,credential);}});
            }catch(Exception e){s.fail(attempt,label("Saved login cannot be used. Scan again; the record was retained.","存号当前不可用，请重新扫码；原记录已保留。"));}});
        }catch(Exception e){if(session!=null)session.close();message(a,label("Current game SDK is unsupported","当前原神 SDK 不支持存号登录"));}
    }
    private static final class Sdk {
        final String appId,client,device;
        final URI create,query;
        final Object requestUtils,gson,passport;
        final Method sign,toJson,verify;
        final Class<?> accountType,callbackType;
        Sdk() throws Exception {
            if(!Boolean.TRUE.equals(type("com.miHoYo.sdk.platform.MDKInternal").getMethod("isOpenPassport").invoke(null)))throw new Exception();
            Object config=get(instance("com.mihoyo.combo.config.ConfigCenter"),"currentConfig");
            if(!"hk4e_cn".equals(get(config,"getGameBiz"))||!"cn".equals(get(config,"getArea"))||((Number)get(config,"getAppId")).intValue()!=4)throw new Exception();
            appId=(String)get(config,"getPassportAppId");
            String base=(String)get(instance("com.mihoyo.platform.account.sdk.PorteInfo"),"getLoginBaseUrl$passport_sdk_release");
            create=GameLoginProtocol.endpoint(base,"createQRLogin");query=GameLoginProtocol.endpoint(base,"queryQRLoginStatus");
            requestUtils=instance("com.mihoyo.platform.account.sdk.network.RequestUtils");Map<?,?> headers=(Map<?,?>)get(requestUtils,"getHeader");
            device=headers==null?null:(String)headers.get("x-rpc-device_id");client=GameLoginProtocol.headers(headers,device,appId).get("x-rpc-client_type");
            sign=requestUtils.getClass().getMethod("createSign",HashMap.class);gson=type("com.google.gson.Gson").getConstructor().newInstance();toJson=gson.getClass().getMethod("toJson",Object.class);
            passport=instance(PASSPORT);accountType=type(ACCOUNT);callbackType=type(CALLBACK);
            verify=passport.getClass().getDeclaredMethod("loginVerify",Activity.class,accountType,callbackType,boolean.class);verify.setAccessible(true);
            for(String name:new String[]{"setAid","setMid","setTokenStr"})accountType.getMethod(name,String.class);
            accountType.getMethod("setTokenType",int.class);accountType.getMethod("setLoginType",int.class);
        }
        Map<String,String> headers(HashMap<String,Object> body) throws Exception {
            Map<String,String> headers=GameLoginProtocol.headers((Map<?,?>)get(requestUtils,"getHeader"),device,appId);
            if(!client.equals(headers.get("x-rpc-client_type")))throw new GameLoginProtocol.Failure("Game SDK changed. Reopen login.");
            String signature=(String)sign.invoke(requestUtils,body);
            if(signature==null||!signature.matches("[0-9]+,[A-Za-z0-9]{6},[a-fA-F0-9]{32}"))throw new GameLoginProtocol.Failure("SDK signature not ready");
            headers.put("DS",signature);return headers;
        }
        void verify(Activity activity,GameLoginProtocol.Credential credential,Object callback) throws Exception {
            Object account=accountType.getConstructor().newInstance();
            accountType.getMethod("setAid",String.class).invoke(account,credential.aid);accountType.getMethod("setMid",String.class).invoke(account,credential.mid);
            accountType.getMethod("setTokenStr",String.class).invoke(account,credential.token);accountType.getMethod("setTokenType",int.class).invoke(account,1);accountType.getMethod("setLoginType",int.class).invoke(account,7);
            verify.invoke(passport,activity,account,callback,true);
        }
    }
    private static final class Session {
        final WeakReference<Activity> activity;
        final Object owner,originalCallback;
        final Sdk sdk;
        final long started=SystemClock.elapsedRealtime();
        volatile int generation;
        volatile boolean verifying,closed,handoff;
        boolean saving;
        volatile HttpURLConnection connection;
        volatile Future<?> task;
        JSONObject archive;
        AlertDialog dialog;
        ImageView image;
        TextView state;
        Session(Activity a,Sdk sdk) throws Exception{activity=new WeakReference<>(a);owner=manager;originalCallback=callback();this.sdk=sdk;}
        boolean current(int attempt){return session==this&&!closed&&generation==attempt;}
        boolean polling(int attempt){return current(attempt)&&!verifying&&!Thread.currentThread().isInterrupted()&&SystemClock.elapsedRealtime()-started<GameLoginProtocol.LIFETIME;}
        void show(){
            Activity a=activity.get();LinearLayout box=new LinearLayout(a);box.setOrientation(LinearLayout.VERTICAL);box.setPadding(dp(a,16),dp(a,8),dp(a,16),dp(a,8));
            image=new ImageView(a);int size=Math.min(dp(a,260),(int)(a.getResources().getDisplayMetrics().widthPixels*.6f));box.addView(image,new LinearLayout.LayoutParams(-1,size));
            state=new TextView(a);state.setTextSize(13);state.setPadding(0,dp(a,12),0,dp(a,8));box.addView(state);
            dialog=new AlertDialog.Builder(a).setTitle(label("Genshin · QR login / Accounts","原神 · 扫码登录 / 存号")).setView(box)
                .setNeutralButton(label("Refresh QR","刷新二维码"),null).setNegativeButton(android.R.string.cancel,(d,w)->close()).create();
            dialog.setOnDismissListener(d->{if(!handoff)close();});dialog.show();dialog.getButton(AlertDialog.BUTTON_NEUTRAL).setOnClickListener(v->{if(!verifying){close();openQr(a);}});
        }
        void setStatus(String value){status=value;if(state!=null)state.setText(value);}
        void refresh(){int attempt=++generation;setStatus(label("Creating official game QR code…","正在获取游戏登录二维码…"));task=WORK.submit(()->poll(attempt));}
        JSONObject post(URI url,HashMap<String,Object> body,int attempt) throws Exception {
            if(!polling(attempt))throw new InterruptedException();HttpURLConnection net=(HttpURLConnection)url.toURL().openConnection();connection=net;
            try{
                if(!polling(attempt))throw new InterruptedException();net.setRequestMethod("POST");net.setInstanceFollowRedirects(false);net.setConnectTimeout(10000);net.setReadTimeout(10000);
                Map<String,String> headers=sdk.headers(body);for(Map.Entry<String,String> header:headers.entrySet())net.setRequestProperty(header.getKey(),header.getValue());
                net.setRequestProperty("Content-Type","application/json; charset=utf-8");net.setRequestProperty("Accept","application/json");
                byte[] bytes=((String)sdk.toJson.invoke(sdk.gson,body)).getBytes(StandardCharsets.UTF_8);net.setDoOutput(true);net.setFixedLengthStreamingMode(bytes.length);
                try(OutputStream out=net.getOutputStream()){out.write(bytes);}int code=net.getResponseCode();if(code!=200)throw new GameLoginProtocol.Failure("Official login HTTP "+code);
                try(InputStream input=net.getInputStream();ByteArrayOutputStream out=new ByteArrayOutputStream()){
                    byte[] buffer=new byte[4096];int count;while((count=input.read(buffer))!=-1){if(!polling(attempt))throw new InterruptedException();if(out.size()+count>GameLoginProtocol.MAX_BYTES)throw new GameLoginProtocol.Failure("Official QR response too large");out.write(buffer,0,count);}
                    return new JSONObject(new String(out.toByteArray(),StandardCharsets.UTF_8));
                }
            }finally{net.disconnect();if(connection==net)connection=null;}
        }
        void poll(int attempt){try{
            JSONObject createdReply=post(sdk.create,new HashMap<>(),attempt),created=GameLoginProtocol.data(createdReply);String ticket=GameLoginProtocol.ticket(created),url=created.getString("url");
            BitMatrix matrix=new QRCodeWriter().encode(url,BarcodeFormat.QR_CODE,512,512);int[] pixels=new int[512*512];for(int y=0;y<512;y++)for(int x=0;x<512;x++)pixels[y*512+x]=matrix.get(x,y)?Color.BLACK:Color.WHITE;
            Bitmap bitmap=Bitmap.createBitmap(pixels,512,512,Bitmap.Config.ARGB_8888);
            MAIN.post(()->{if(current(attempt)){image.setImageBitmap(bitmap);setStatus(label("Scan with the official app and confirm. The verified account will be saved automatically.","用官方应用扫码并确认，通过校验后自动存号。"));}});
            while(polling(attempt)){
                Thread.sleep(2000);HashMap<String,Object> body=new HashMap<>();body.put("ticket",ticket);JSONObject reply=post(sdk.query,body,attempt),data=GameLoginProtocol.data(reply);
                String phase=GameLoginProtocol.state(data,sdk.appId,sdk.client);
                if(phase.equals("Confirmed")){
                    GameLoginProtocol.Credential credential=GameLoginProtocol.credential(data,sdk.appId,sdk.client);
                    JSONObject saved=new JSONObject().put("schema",1).put("appId",sdk.appId).put("client",sdk.client).put("device",sdk.device)
                        .put("created",createdReply).put("confirmedResponse",reply).put("confirmed",data).put("sdkHeaders",new JSONObject(GameLoginProtocol.headers((Map<?,?>)get(sdk.requestUtils,"getHeader"),sdk.device,sdk.appId))).put("scannedAt",System.currentTimeMillis());
                    MAIN.post(()->{if(current(attempt)){archive=saved;verify(attempt,credential);}});return;
                }
                if(phase.equals("Scanned"))MAIN.post(()->{if(current(attempt))setStatus(label("Scanned. Confirm on your device.","已扫码，请在扫码设备上确认。"));});
            }
            fail(attempt,label("QR expired. Refresh to try again.","二维码已过期，请刷新。"));
        }catch(InterruptedException e){Thread.currentThread().interrupt();}catch(GameLoginProtocol.Failure e){fail(attempt,e.getMessage());}catch(Exception e){fail(attempt,label("QR request failed. Check the game network and refresh.","二维码请求失败，请检查游戏网络后刷新。"));}}
        void verify(int attempt,GameLoginProtocol.Credential credential){
            if(!current(attempt)||verifying)return;
            try{
                if(!live(activity.get())||owner!=manager||originalCallback!=callback()||!pending)throw new Exception();
                verifying=true;setStatus(label("Verifying with the original game SDK…","正在通过原神 SDK 校验…"));dialog.getButton(AlertDialog.BUTTON_NEUTRAL).setEnabled(false);
                Object proxy=Proxy.newProxyInstance(loader,new Class<?>[]{sdk.callbackType},(self,method,args)->{
                    if(method.getDeclaringClass()==Object.class){if(method.getName().equals("toString"))return "ZakoGameLoginCallback";if(method.getName().equals("hashCode"))return System.identityHashCode(self);if(method.getName().equals("equals"))return args!=null&&self==args[0];}
                    if(method.getName().equals("onSuccess")){Object account=args!=null&&args.length>0?args[0]:null;MAIN.post(()->verified(attempt,credential,account));}
                    else if(method.getName().equals("onFailed")||method.getName().equals("onCancel")||method.getName().equals("onClose")){
                        int code=args!=null&&args.length>0&&args[0] instanceof Number?((Number)args[0]).intValue():0;
                        fail(attempt,label("Official verification did not complete (","原神校验未完成（")+code+label("). Scan again or finish verification in the original login UI.","）。请重新扫码，或在原登录界面完成验证。"));
                    }
                    return null;
                });
                sdk.verify(activity.get(),credential,proxy);
                MAIN.postDelayed(()->{if(current(attempt)&&verifying&&!handoff)fail(attempt,label("Game verification timed out. Return to the official login UI.","原神登录校验超时，请返回原登录界面。"));},60000);
            }catch(Exception e){fail(attempt,label("Current login screen changed or SDK verification is unavailable.","登录界面已变化或 SDK 校验暂不可用。"));}
        }
        void verified(int attempt,GameLoginProtocol.Credential credential,Object account){
            if(!current(attempt)||!verifying||handoff||saving)return;
            try{
                if(!live(activity.get())||owner!=manager||originalCallback!=callback()||!sdk.accountType.isInstance(account)||!credential.aid.equals(get(account,"getAid"))||!credential.mid.equals(get(account,"getMid")))throw new Exception();
                Object selected=instance("com.miHoYo.sdk.platform.module.passport.MDKAccountManager").getClass().getMethod("getFirstAccount",boolean.class).invoke(instance("com.miHoYo.sdk.platform.module.passport.MDKAccountManager"),true);
                if(selected==null||!credential.aid.equals(get(selected,"getUid")))throw new Exception();
                saving=true;
                if(!autoSave){continueLogin(attempt);return;}
                try{
                    Object updatedToken=get(account,"getTokenStr"),updatedType=get(account,"getTokenType");
                    if(updatedToken instanceof String&&updatedType instanceof Number&&((Number)updatedType).intValue()==1){
                        GameLoginProtocol.Credential refreshed=new GameLoginProtocol.Credential(credential.aid,credential.mid,(String)updatedToken);
                        archive.put("verifiedCredential",new JSONObject().put("aid",refreshed.aid).put("mid",refreshed.mid).put("token",refreshed.token).put("tokenType",1));
                    }
                }catch(Exception ignored){}
                archive.put("verifiedAccount",new JSONObject((String)sdk.toJson.invoke(sdk.gson,account))).put("verifiedAt",System.currentTimeMillis());
                setStatus(label("Account verified. Saving encrypted login…","账号校验成功，正在加密存号…"));
                JSONObject snapshot=archive;
                WORK.execute(()->{boolean saved=false;try{store().save(credential,snapshot);saved=true;}catch(Exception ignored){}boolean success=saved;
                    MAIN.post(()->{if(!current(attempt))return;if(!success)message(activity.get(),label("Login verified, but saving failed. Existing saved accounts were retained.","登录已校验，但存号失败；已保留原有存号。"));continueLogin(attempt);});});
            }catch(Exception e){fail(attempt,label("SDK returned a different account. Login was not continued.","SDK 返回账号不一致，未继续登录。"));}
        }
        void continueLogin(int attempt){
            if(!current(attempt))return;
            try{
                if(owner!=manager||callback()!=originalCallback||!live(activity.get())||!pending)throw new Exception();
                handoff=true;setStatus(label("Continuing official game login…","正在继续原神登录…"));owner.getClass().getMethod("autoLogin").invoke(owner);if(dialog!=null)dialog.dismiss();removeEntry();
                MAIN.postDelayed(()->{if(session==this)close();},60000);
            }catch(Exception e){handoff=false;fail(attempt,label("SDK continuation did not complete. Return to the original game login UI.","SDK 后续登录未完成，请返回原神原登录界面。"));}
        }
        void fail(int attempt,String value){MAIN.post(()->{if(!current(attempt)||handoff)return;verifying=false;++generation;stopNetwork();setStatus(value);if(dialog!=null)dialog.getButton(AlertDialog.BUTTON_NEUTRAL).setEnabled(true);});}
        void stopNetwork(){Future<?> f=task;if(f!=null)f.cancel(true);HttpURLConnection net=connection;if(net!=null)net.disconnect();connection=null;}
        void close(){if(closed)return;closed=true;++generation;stopNetwork();if(session==this)session=null;archive=null;if(image!=null)image.setImageDrawable(null);if(dialog!=null&&dialog.isShowing())dialog.dismiss();activity.clear();updateEntry();}
    }
    private GameAccounts(){}
}
