package dev.samsara.menu;

import android.app.AlertDialog;
import android.content.Context;
import android.graphics.*;
import android.media.*;
import android.os.*;
import android.util.AtomicFile;
import android.widget.ImageView;
import com.google.zxing.BarcodeFormat;
import com.google.zxing.qrcode.QRCodeWriter;
import org.json.*;
import java.io.*;
import java.net.*;
import java.nio.charset.StandardCharsets;
import java.util.*;
import java.util.concurrent.*;

final class MusicController {
    static final class Snapshot {
        String title="Music",artist="",line="",secondary="",status="Search a song in Misc > Music Player";
        boolean playing,loggedIn,loading,karaoke;
        int position,duration,coverVersion;float highlight;
        byte[] cover;String[] tracks=new String[0];
    }
    private final Context context;
    private final Handler main=new Handler(Looper.getMainLooper());
    private final ExecutorService network=Executors.newFixedThreadPool(3);
    private final NeteaseMusic api=new NeteaseMusic();
    private final android.content.SharedPreferences preferences;
    private final AtomicFile session;
    private final Runnable timer=new Runnable(){public void run(){publish();main.postDelayed(this,100);}};
    private volatile Snapshot snapshot=new Snapshot();
    private List<NeteaseMusic.Track> results=new ArrayList<>(),queue=new ArrayList<>();
    private List<MusicLyrics.Line> lyrics=Collections.emptyList(),translated=Collections.emptyList();
    private MediaPlayer player;
    private File audioFile;
    private final File audioDirectory;
    private Runnable prepareTimeout;
    private NeteaseMusic.Track track;
    private int selected=-1,position=0,duration=0,coverVersion=0,mode=0,offset=0;
    private volatile int generation=0;
    private volatile int loginGeneration=0;
    private float volume=.7f;
    private boolean playing=false,loading=false,trial=false,wantPlay=false;
    private volatile boolean disposed=false;
    private String status="Search a song in Misc > Music Player";
    private byte[] cover;
    private String lyricStatus="No timed lyrics / instrumental";
    private AlertDialog loginDialog;
    private long lastSaved=0;

    MusicController(Context context){
        this.context=context;preferences=context.getSharedPreferences("samsara-music",Context.MODE_PRIVATE);
        audioDirectory=new File(context.getCacheDir(),"samsara-music");audioDirectory.mkdirs();
        File[] oldAudio=audioDirectory.listFiles();if(oldAudio!=null)for(File file:oldAudio)if(file.getName().startsWith("audio-")&&file.lastModified()<System.currentTimeMillis()-6*60*60*1000L)file.delete();
        File directory=new File(context.getNoBackupFilesDir(),"samsara-music");directory.mkdirs();session=new AtomicFile(new File(directory,"session"));
        try{api.cookie=new String(NeteaseMusic.read(session.openRead(),16384),StandardCharsets.UTF_8);}catch(Exception ignored){}
        try{
            JSONArray array=new JSONArray(preferences.getString("queue","[]"));
            for(int i=0;i<Math.min(100,array.length());i++){JSONObject o=array.getJSONObject(i);queue.add(new NeteaseMusic.Track(o.getLong("id"),o.optString("title"),o.optString("artist"),o.optString("cover"),o.optInt("duration")));}
            selected=preferences.getInt("selected",-1);if(selected>=0&&selected<queue.size()){track=queue.get(selected);position=preferences.getInt("position",0);duration=track.duration;status="Paused";}
        }catch(Exception ignored){}
        main.post(timer);
    }
    Snapshot snapshot(){return snapshot;}
    void command(int action,int value,String query){main.post(()->handle(action,value,query));}
    private void handle(int action,int value,String query){
        if(disposed)return;
        switch(action){
            case 1:search(query,false);break;
            case 2:login();break;
            case 3:advance(-1);break;
            case 4:
                if(loading){wantPlay=!wantPlay;status=wantPlay?"Loading audio":"Will stay paused";break;}
                if(player==null){if(track!=null)play(track,position);else status="Choose a search result first";}
                else if(playing)pause();else try{player.start();playing=true;wantPlay=true;status=trial?"Preview audio":"Playing";}catch(Exception e){fail("Playback unavailable");}
                break;
            case 5:advance(1);break;
            case 6:
                if(duration>0)try{position=(int)(Math.max(0,Math.min(1000000,value))/1000000d*duration);if(player!=null&&!loading)player.seekTo(position,MediaPlayer.SEEK_CLOSEST);save();}catch(Exception ignored){}
                break;
            case 7:if(value>=0&&value<results.size()){queue=new ArrayList<>(results);selected=value;play(queue.get(selected),0);}break;
            case 8:
                ++loginGeneration;api.cookie="";session.delete();status="Signed out";if(loginDialog!=null)loginDialog.dismiss();break;
            case 9:search(query,true);break;
            case 10:++generation;loading=false;wantPlay=false;releasePlayer();status="Stopped";save();break;
            case 11:volume=Math.max(0,Math.min(1,value/1000f));if(player!=null)player.setVolume(volume,volume);break;
            case 12:offset=Math.max(-5000,Math.min(5000,value));break;
            case 13:mode=Math.max(0,Math.min(2,value));break;
            default:break;
        }
        publish();
    }
    private void search(String text,boolean playlist){
        String query=text==null?"":text.trim();if(query.isEmpty()){status=playlist?"Enter a playlist ID":"Enter a song or artist";return;}
        int request=++searchGeneration;results=new ArrayList<>();status="Searching…";
        network.execute(()->{
            try{List<NeteaseMusic.Track> found=playlist?api.playlist(query):api.search(query);main.post(()->{if(disposed||request!=searchGeneration)return;results=found;status=found.isEmpty()?"No songs found":"Choose a song";publish();});}
            catch(Exception e){main.post(()->{if(request==searchGeneration&&!disposed){status=safeError(e);publish();}});}
        });
    }
    private int searchGeneration=0;
    private void play(NeteaseMusic.Track song,int start){
        int request=++generation;releasePlayer();track=song;position=Math.max(0,start);duration=song.duration;loading=true;wantPlay=true;trial=false;
        lyrics=translated=Collections.emptyList();lyricStatus="Loading lyrics…";cover=null;coverVersion++;status="Loading audio…";publish();save();
        network.execute(()->{
            File downloaded=null;
            try{
                if(disposed||request!=generation)return;
                NeteaseMusic.Song audio=api.song(song.id,stage->main.post(()->{if(request==generation&&!disposed){status=stage;publish();}}));
                if(disposed||request!=generation)return;
                downloaded=File.createTempFile("audio-",".cache",audioDirectory);
                MusicAudio.download(audio.url,downloaded,()->!disposed&&request==generation,(bytes,total)->main.post(()->{
                    if(request==generation&&!disposed){status=total>0?"Downloading audio "+(bytes*100/total)+"%":"Downloading audio "+(bytes/1024)+" KB";publish();}
                }));
                File ready=downloaded;downloaded=null;
                main.post(()->{if(disposed||request!=generation){ready.delete();return;}prepare(audio,ready,request);});
            }catch(Exception e){android.util.Log.w("SamsaraMusic","Audio load failed: "+e.getClass().getSimpleName());main.post(()->{if(request==generation&&!disposed){loading=false;status=safeError(e);publish();}});}
            finally{if(downloaded!=null)downloaded.delete();}
        });
        network.execute(()->{
            try{
                JSONObject root=api.lyrics(song.id);JSONObject yrc=root.optJSONObject("yrc"),lrc=root.optJSONObject("lrc"),trans=root.optJSONObject("tlyric");
                List<MusicLyrics.Line> lines=MusicLyrics.parse(yrc==null?"":yrc.optString("lyric"),true);
                if(lines.isEmpty())lines=MusicLyrics.parse(lrc==null?"":lrc.optString("lyric"),false);
                List<MusicLyrics.Line> ready=lines,translation=MusicLyrics.parse(trans==null?"":trans.optString("lyric"),false);
                main.post(()->{if(request==generation&&!disposed){lyrics=ready;translated=translation;lyricStatus="No timed lyrics / instrumental";publish();}});
            }catch(Exception ignored){main.post(()->{if(request==generation&&!disposed){lyricStatus="Lyrics unavailable";publish();}});}
        });
        network.execute(()->{
            try{byte[] image=cover(song.cover);main.post(()->{if(request==generation&&!disposed){cover=image;coverVersion++;publish();}});}catch(Exception ignored){}
        });
    }
    private void prepare(NeteaseMusic.Song song,File file,int request){
        audioFile=file;
        try{
            MediaPlayer media=new MediaPlayer();player=media;
            try(FileInputStream input=new FileInputStream(file)){media.setDataSource(input.getFD(),0,file.length());}
            media.setAudioAttributes(new AudioAttributes.Builder().setUsage(AudioAttributes.USAGE_GAME).setContentType(AudioAttributes.CONTENT_TYPE_MUSIC).build());
            media.setVolume(volume,volume);trial=song.trial;status="Preparing audio…";
            media.setOnPreparedListener(p->{
                if(request!=generation||p!=player)return;
                if(prepareTimeout!=null){main.removeCallbacks(prepareTimeout);prepareTimeout=null;}
                loading=false;duration=Math.max(0,p.getDuration());position=Math.min(Math.max(0,position),Math.max(0,duration-1));
                if(position>0)p.seekTo(position,MediaPlayer.SEEK_CLOSEST);
                if(wantPlay){p.start();playing=true;}status=trial?"Preview audio":playing?"Playing":"Paused";publish();save();
            });
            media.setOnCompletionListener(p->{if(p!=player||request!=generation)return;playing=false;position=duration;if(mode==1)play(track,0);else advance(1);});
            media.setOnErrorListener((p,what,extra)->{if(p==player&&request==generation){android.util.Log.w("SamsaraMusic","Local player error "+what+" / "+extra);fail("Audio error "+what+" / "+extra);}return true;});
            prepareTimeout=()->{if(request==generation&&player==media&&loading)fail("Audio preparation timed out");};main.postDelayed(prepareTimeout,15000);
            media.prepareAsync();
        }catch(Exception e){fail(safeError(e));}
    }
    private void advance(int direction){
        if(queue.isEmpty()){status="Playback queue is empty";return;}
        selected=mode==2&&queue.size()>1?(selected+1+new Random().nextInt(queue.size()-1))%queue.size():Math.floorMod(selected+direction,queue.size());
        play(queue.get(selected),0);
    }
    private void releasePlayer(){playing=false;if(prepareTimeout!=null){main.removeCallbacks(prepareTimeout);prepareTimeout=null;}if(player!=null){try{player.reset();}catch(Exception ignored){}try{player.release();}catch(Exception ignored){}player=null;}if(audioFile!=null){audioFile.delete();audioFile=null;}}
    private void fail(String message){releasePlayer();loading=false;wantPlay=false;status=message;publish();}
    void pauseHost(){main.post(()->{if(loading)wantPlay=false;if(playing)pause();});}
    private void pause(){if(player!=null)try{position=player.getCurrentPosition();player.pause();}catch(Exception ignored){}playing=false;wantPlay=false;status="Paused";save();publish();}
    void close(){main.post(()->{disposed=true;++generation;++loginGeneration;save();releasePlayer();main.removeCallbacks(timer);if(loginDialog!=null)loginDialog.dismiss();network.shutdownNow();});}
    private void save(){
        if(disposed&&track==null)return;
        try{JSONArray array=new JSONArray();for(NeteaseMusic.Track item:queue)array.put(new JSONObject().put("id",item.id).put("title",item.title).put("artist",item.artist).put("cover",item.cover).put("duration",item.duration));preferences.edit().putString("queue",array.toString()).putInt("selected",selected).putInt("position",position).apply();}catch(Exception ignored){}
    }
    private void publish(){
        if(disposed)return;
        if(player!=null&&!loading)try{position=player.getCurrentPosition();}catch(Exception ignored){}
        Snapshot s=new Snapshot();if(track!=null){s.title=track.title;s.artist=track.artist;}
        s.position=position;s.duration=duration;s.playing=playing;s.loading=loading;s.loggedIn=api.cookie.contains("MUSIC_U=");s.status=status;s.cover=cover;s.coverVersion=coverVersion;
        long time=(long)position+offset;int index=MusicLyrics.index(lyrics,time);
        if(index>=0){MusicLyrics.Line line=lyrics.get(index);s.line=line.text;s.highlight=MusicLyrics.progress(line,time);s.karaoke=!line.words.isEmpty();
            int t=MusicLyrics.index(translated,line.time);if(t>=0&&Math.abs(translated.get(t).time-line.time)<1200)s.secondary=translated.get(t).text;
            else if(index+1<lyrics.size())s.secondary=lyrics.get(index+1).text;
        }else s.line=lyrics.isEmpty()?(track==null?"Lyrics":lyricStatus):"…";
        s.tracks=new String[results.size()];for(int i=0;i<results.size();i++)s.tracks[i]=results.get(i).title+" — "+results.get(i).artist;
        snapshot=s;
        if(playing&&SystemClock.uptimeMillis()-lastSaved>5000){lastSaved=SystemClock.uptimeMillis();save();}
    }
    private static String safeError(Exception error){String message=error.getMessage();return message==null?error.getClass().getSimpleName():message.substring(0,Math.min(160,message.length()));}
    private static byte[] cover(String address)throws Exception{
        URI uri=new URI(address.replaceFirst("^http://","https://")+(address.contains("?")?"&":"?")+"param=192y192");String host=uri.getHost();
        if(!"https".equals(uri.getScheme())||host==null||!(host.endsWith(".music.126.net")||host.endsWith(".music.163.com")))throw new IOException("Invalid cover host");
        HttpURLConnection connection=(HttpURLConnection)uri.toURL().openConnection();byte[] bytes;
        try{connection.setConnectTimeout(6000);connection.setReadTimeout(8000);connection.setInstanceFollowRedirects(false);bytes=NeteaseMusic.read(connection.getInputStream(),4*1024*1024);}finally{connection.disconnect();}
        BitmapFactory.Options bounds=new BitmapFactory.Options();bounds.inJustDecodeBounds=true;BitmapFactory.decodeByteArray(bytes,0,bytes.length,bounds);
        if(bounds.outWidth<=0||bounds.outHeight<=0||bounds.outWidth>10000||bounds.outHeight>10000)throw new IOException("Invalid cover dimensions");
        BitmapFactory.Options options=new BitmapFactory.Options();options.inSampleSize=Math.max(1,Math.max(bounds.outWidth,bounds.outHeight)/192);
        Bitmap source=BitmapFactory.decodeByteArray(bytes,0,bytes.length,options);if(source==null)throw new IOException("Invalid cover");
        Bitmap image=Bitmap.createScaledBitmap(source,96,96,true);int[] pixels=new int[96*96];image.getPixels(pixels,0,96,0,0,96,96);byte[] rgba=new byte[pixels.length*4];
        for(int i=0;i<pixels.length;i++){int p=pixels[i];rgba[i*4]=(byte)(p>>16);rgba[i*4+1]=(byte)(p>>8);rgba[i*4+2]=(byte)p;rgba[i*4+3]=(byte)(p>>>24);}
        if(image!=source)image.recycle();source.recycle();return rgba;
    }
    private void login(){
        if(loginDialog!=null){loginDialog.show();return;}
        int request=++loginGeneration;ImageView view=new ImageView(context);view.setBackgroundColor(Color.WHITE);view.setPadding(24,24,24,24);
        loginDialog=new AlertDialog.Builder(context).setTitle("NetEase · preparing QR code").setView(view).setNegativeButton(android.R.string.cancel,null).create();
        loginDialog.setOnDismissListener(d->{++loginGeneration;loginDialog=null;});loginDialog.show();
        network.execute(()->{
            try{
                JSONObject key=api.weapi("login/qrcode/unikey",new JSONObject().put("type",1)).json;String unikey=key.optString("unikey");if(unikey.isEmpty())throw new IOException("QR login unavailable");
                com.google.zxing.common.BitMatrix bits=new QRCodeWriter().encode("https://music.163.com/login?codekey="+unikey,BarcodeFormat.QR_CODE,320,320);
                Bitmap image=Bitmap.createBitmap(320,320,Bitmap.Config.ARGB_8888);int[] pixels=new int[320*320];for(int y=0;y<320;y++)for(int x=0;x<320;x++)pixels[y*320+x]=bits.get(x,y)?Color.BLACK:Color.WHITE;image.setPixels(pixels,0,320,0,0,320,320);
                main.post(()->{if(request==loginGeneration&&loginDialog!=null){view.setImageBitmap(image);loginDialog.setTitle("Scan with NetEase Cloud Music");}});
                for(int i=0;i<90&&!disposed&&request==loginGeneration;i++){
                    Thread.sleep(2000);NeteaseMusic.Reply reply=api.weapi("login/qrcode/client/login",new JSONObject().put("key",unikey).put("type",1));int code=reply.json.optInt("code");
                    if(code==803){
                        StringJoiner cookies=new StringJoiner("; ");for(String item:reply.cookies)cookies.add(item.split(";",2)[0]);String value=cookies.toString();
                        if(!value.contains("MUSIC_U="))throw new IOException("Login returned no session");
                        main.post(()->{if(request==loginGeneration&&!disposed){
                            FileOutputStream stream=null;
                            try{stream=session.startWrite();stream.write(value.getBytes(StandardCharsets.UTF_8));session.finishWrite(stream);api.cookie=value;status="Signed in";if(loginDialog!=null)loginDialog.dismiss();}
                            catch(Exception error){if(stream!=null)session.failWrite(stream);status="Cannot save login session";}
                            publish();
                        }});return;
                    }
                    if(code==800)throw new IOException("QR code expired");
                    if(code==802)main.post(()->{if(request==loginGeneration&&loginDialog!=null)loginDialog.setTitle("Confirm in NetEase Cloud Music");});
                }
            }catch(Exception e){main.post(()->{if(request==loginGeneration&&!disposed){status=safeError(e);if(loginDialog!=null)loginDialog.setTitle(status);publish();}});}
        });
    }
}
