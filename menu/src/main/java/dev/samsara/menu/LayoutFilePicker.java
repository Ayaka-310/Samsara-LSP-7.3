package dev.samsara.menu;

import android.app.Activity;
import android.app.Fragment;
import android.content.Context;
import android.content.ContextWrapper;
import android.content.Intent;
import android.net.Uri;
import android.os.Bundle;
import java.io.File;
import java.io.InputStream;
import java.io.FileOutputStream;
import java.util.concurrent.Executors;

public final class LayoutFilePicker extends Fragment {
    private static final String TAG="zako-layout-picker";
    private boolean launched;

    static void open(Context context) {
        while(context instanceof ContextWrapper&&!(context instanceof Activity))
            context=((ContextWrapper)context).getBaseContext();
        if(!(context instanceof Activity)){result("","No active game activity");return;}
        Activity activity=(Activity)context;
        activity.runOnUiThread(()->{
            if(activity.isFinishing()||activity.isDestroyed())return;
            if(activity.getFragmentManager().findFragmentByTag(TAG)!=null)return;
            try{
                activity.getFragmentManager().beginTransaction().add(new LayoutFilePicker(),TAG).commit();
            }catch(Exception error){result("","Cannot open file picker: "+error.getMessage());}
        });
    }
    @Override public void onCreate(Bundle state) {
        super.onCreate(state);
        if(state!=null){finish();return;}
        setRetainInstance(true);
    }
    @Override public void onResume() {
        super.onResume();
        if(launched)return;
        launched=true;
        try{
            Intent intent=new Intent(Intent.ACTION_OPEN_DOCUMENT);
            intent.addCategory(Intent.CATEGORY_OPENABLE);
            intent.setType("*/*");
            intent.addFlags(Intent.FLAG_GRANT_READ_URI_PERMISSION);
            startActivityForResult(intent,721);
        }catch(Exception error){result("","Cannot open file picker: "+error.getMessage());finish();}
    }
    @Override public void onActivityResult(int request,int code,Intent data) {
        super.onActivityResult(request,code,data);
        if(request!=721)return;
        Activity activity=getActivity();
        Uri uri=data==null?null:data.getData();
        finish();
        if(code!=Activity.RESULT_OK||uri==null||activity==null){result("","File selection cancelled");return;}
        Context context=activity.getApplicationContext();
        java.util.concurrent.ExecutorService worker=Executors.newSingleThreadExecutor();
        worker.execute(()->{
            File temporary=null;
            try{
                File directory=new File(context.getFilesDir(),"samsara-ui-v3/features");
                if(!directory.isDirectory()&&!directory.mkdirs())throw new Exception("Cannot create private directory");
                temporary=File.createTempFile("layout-",".tmp",directory);
                try(InputStream input=context.getContentResolver().openInputStream(uri);
                    FileOutputStream output=new FileOutputStream(temporary)){
                    if(input==null)throw new Exception("Cannot read selected document");
                    byte[] buffer=new byte[8192];int count;long total=0;
                    while((count=input.read(buffer))!=-1){
                        total+=count;
                        output.write(buffer,0,count);
                    }
                    if(total==0)throw new Exception("Empty file");
                    output.getFD().sync();
                }
                String path=temporary.getAbsolutePath();
                result(path,"");
            }catch(Exception error){
                if(temporary!=null)temporary.delete();
                result("","Import failed: "+error.getMessage());
            }finally{worker.shutdown();}
        });
    }
    private void finish(){
        if(isAdded())getFragmentManager().beginTransaction().remove(this).commitAllowingStateLoss();
    }
    private static synchronized void result(String path,String message){pendingPath=path;pendingMessage=message;pending=true;}
    private static boolean pending;
    private static String pendingPath="",pendingMessage="";
    static synchronized void poll(){
        if(pending){pending=false;NativeBridge.layoutSelection(pendingPath,pendingMessage);}
    }
}
