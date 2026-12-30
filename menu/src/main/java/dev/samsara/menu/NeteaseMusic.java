// Android adaptation based on DangoMusic by Sorihiko, GPL-3.0; see NOTICE.
package dev.samsara.menu;

import org.json.*;
import java.io.*;
import java.net.*;
import java.nio.charset.StandardCharsets;
import java.security.*;
import java.math.BigInteger;
import java.util.*;
import javax.crypto.*;
import javax.crypto.spec.*;

final class NeteaseMusic {
    static final class Track {
        final long id;final String title,artist,cover;final int duration;
        Track(long id,String title,String artist,String cover,int duration){this.id=id;this.title=title;this.artist=artist;this.cover=cover;this.duration=duration;}
    }
    static final class Reply {JSONObject json;List<String> cookies=new ArrayList<>();}
    static final class Song {String url;boolean trial;}
    volatile String cookie="";
    private static final SecureRandom RANDOM=new SecureRandom();
    private static final String MODULUS="00e0b509f6259df8642dbc35662901477df22677ec152b5ff68ace615bb7b725152b3ab17a876aea8a5aa76d2e417629ec4ee341f56135fccf695280104e0312ecbda92557c93870114af6c9d05c4f7f0c3685b7a46bee255932575cce10b424d813cfe4875d3e82047b97ddef52741d546b8e289dc6935b3ece0462db0a22b8e7";
    private static String aes(String text,String key)throws Exception{
        Cipher cipher=Cipher.getInstance("AES/CBC/PKCS5Padding");cipher.init(Cipher.ENCRYPT_MODE,new SecretKeySpec(key.getBytes(StandardCharsets.UTF_8),"AES"),new IvParameterSpec("0102030405060708".getBytes(StandardCharsets.US_ASCII)));
        return Base64.getEncoder().encodeToString(cipher.doFinal(text.getBytes(StandardCharsets.UTF_8)));
    }
    private static String encode(String s)throws Exception{return URLEncoder.encode(s,"UTF-8");}
    private Reply request(String address,String body)throws Exception{
        URL url=new URL(address);if(!url.getProtocol().equals("https")||!(url.getHost().equals("music.163.com")||url.getHost().endsWith(".music.163.com")))throw new IOException("Invalid API host");
        HttpURLConnection connection=(HttpURLConnection)url.openConnection();
        try{
            connection.setConnectTimeout(8000);connection.setReadTimeout(12000);connection.setInstanceFollowRedirects(false);
            connection.setRequestProperty("User-Agent","Mozilla/5.0 (Windows NT 10.0; Win64; x64) AppleWebKit/537.36 (KHTML, like Gecko) Chrome/124.0.0.0 Safari/537.36");connection.setRequestProperty("Referer","https://music.163.com/");
            connection.setRequestProperty("Accept","application/json");
            connection.setRequestProperty("Cookie",cookie.isEmpty()?"os=pc; appver=2.10.13":cookie);
            if(body!=null){connection.setRequestMethod("POST");connection.setDoOutput(true);connection.setRequestProperty("Content-Type","application/x-www-form-urlencoded");try(OutputStream out=connection.getOutputStream()){out.write(body.getBytes(StandardCharsets.UTF_8));}}
            int code=connection.getResponseCode();if(code!=200)throw new IOException("NetEase HTTP "+code);
            Reply reply=new Reply();reply.json=new JSONObject(new String(read(connection.getInputStream(),2*1024*1024),StandardCharsets.UTF_8));
            for(Map.Entry<String,List<String>> entry:connection.getHeaderFields().entrySet())if(entry.getKey()!=null&&entry.getKey().equalsIgnoreCase("Set-Cookie"))reply.cookies.addAll(entry.getValue());
            return reply;
        }finally{connection.disconnect();}
    }
    static byte[] read(InputStream in,int limit)throws Exception{
        try(InputStream input=in;ByteArrayOutputStream out=new ByteArrayOutputStream()){
            byte[] buffer=new byte[8192];int n;while((n=input.read(buffer))!=-1){if(out.size()+n>limit)throw new IOException("Response too large");out.write(buffer,0,n);}return out.toByteArray();
        }
    }
    Reply weapi(String path,JSONObject payload)throws Exception{
        String chars="abcdefghijklmnopqrstuvwxyzABCDEFGHIJKLMNOPQRSTUVWXYZ0123456789";StringBuilder key=new StringBuilder();for(int i=0;i<16;i++)key.append(chars.charAt(RANDOM.nextInt(chars.length())));
        String sec=key.toString(),params=aes(aes(payload.toString(),"0CoJUm6Qyw8W8jud"),sec);
        String encrypted=new BigInteger(1,new StringBuilder(sec).reverse().toString().getBytes(StandardCharsets.US_ASCII)).modPow(new BigInteger("010001",16),new BigInteger(MODULUS,16)).toString(16);
        while(encrypted.length()<256)encrypted="0"+encrypted;
        return request("https://music.163.com/weapi/"+path,"params="+encode(params)+"&encSecKey="+encrypted);
    }
    private JSONObject eapi(JSONObject payload)throws Exception{
        String path="/api/song/enhance/player/url/v1";JSONObject header=new JSONObject().put("os","pc").put("appver","2.10.13").put("requestId",System.currentTimeMillis()+"_"+RANDOM.nextInt(1000));
        for(String part:cookie.split(";")){String[] pair=part.trim().split("=",2);if(pair.length==2&&(pair[0].equals("MUSIC_U")||pair[0].equals("MUSIC_A")||pair[0].equals("__csrf")))header.put(pair[0],pair[1]);}
        payload.put("header",header);String json=payload.toString();byte[] digest=MessageDigest.getInstance("MD5").digest(("nobody"+path+"use"+json+"md5forencrypt").getBytes(StandardCharsets.UTF_8));
        StringBuilder hex=new StringBuilder();for(byte b:digest)hex.append(String.format(Locale.ROOT,"%02x",b&255));
        Cipher cipher=Cipher.getInstance("AES/ECB/PKCS5Padding");cipher.init(Cipher.ENCRYPT_MODE,new SecretKeySpec("e82ckenh8dichen8".getBytes(StandardCharsets.US_ASCII),"AES"));
        byte[] bytes=cipher.doFinal((path+"-36cd479b6b5-"+json+"-36cd479b6b5-"+hex).getBytes(StandardCharsets.UTF_8));hex.setLength(0);for(byte b:bytes)hex.append(String.format(Locale.ROOT,"%02X",b&255));
        return request("https://interface.music.163.com/eapi/song/enhance/player/url/v1","params="+hex).json;
    }
    List<Track> search(String query)throws Exception{
        Exception failure=new IOException("Search unavailable");
        for(int stage=0;stage<3;stage++)try{
            JSONObject root=stage==1?weapi("cloudsearch/get/web",new JSONObject().put("s",query).put("type",1).put("offset",0).put("limit",40)).json:
                request("https://music.163.com/api/"+(stage==0?"cloudsearch/pc":"search/get/web")+"?s="+encode(query)+"&type=1&offset=0&limit=40",null).json;
            JSONObject result=root.optJSONObject("result");if(result==null)throw new IOException("Search rejected: "+root.optInt("code"));return tracks(result.optJSONArray("songs"));
        }catch(Exception error){failure=error;}
        throw failure;
    }
    List<Track> playlist(String text)throws Exception{
        long id=Long.parseLong(text.trim());if(id<=0)throw new IOException("Invalid playlist ID");
        JSONObject root=request("https://music.163.com/api/v6/playlist/detail?id="+id+"&n=100&s=0",null).json;
        JSONObject list=root.optJSONObject("playlist");if(list==null)throw new IOException("Playlist unavailable");return tracks(list.optJSONArray("tracks"));
    }
    private static List<Track> tracks(JSONArray array)throws Exception{
        List<Track> tracks=new ArrayList<>();if(array==null)return tracks;
        for(int i=0;i<Math.min(array.length(),100);i++){
            JSONObject song=array.optJSONObject(i);if(song==null)continue;long id=song.optLong("id");if(id<=0)continue;
            JSONArray artists=song.optJSONArray("ar");if(artists==null)artists=song.optJSONArray("artists");StringJoiner names=new StringJoiner(" / ");
            if(artists!=null)for(int j=0;j<artists.length();j++){JSONObject artist=artists.optJSONObject(j);if(artist!=null)names.add(artist.optString("name"));}
            JSONObject album=song.optJSONObject("al");if(album==null)album=song.optJSONObject("album");
            tracks.add(new Track(id,song.optString("name"),names.toString(),album==null?"":album.optString("picUrl"),song.optInt("dt",song.optInt("duration"))));
        }return tracks;
    }
    Song song(long id)throws Exception{
        return song(id,stage->{});
    }
    Song song(long id,java.util.function.Consumer<String> progress)throws Exception{
        Song preview=null;
        for(String quality:new String[]{"exhigh","standard","legacy"}){
            progress.accept("Resolving audio: "+quality);
            JSONObject root;
            try{root=quality.equals("legacy")?request("https://music.163.com/api/song/enhance/player/url?ids="+encode("["+id+"]")+"&br=192000",null).json:eapi(new JSONObject().put("ids","["+id+"]").put("level",quality).put("encodeType","mp3"));}
            catch(IOException error){continue;}
            int code=root.optInt("code");if(code==301&&cookie.contains("MUSIC_U="))throw new IOException("Login expired");if(code!=200)continue;
            JSONArray data=root.optJSONArray("data");if(data==null)continue;
            for(int i=0;i<data.length();i++){JSONObject item=data.optJSONObject(i);if(item==null||item.optLong("id")!=id)continue;
                String address=item.optString("url");if(address.isEmpty()||address.equals("null"))continue;
                URI uri=new URI(address);if(uri.getUserInfo()!=null||uri.getHost()==null)continue;
                if(!uri.getScheme().equals("https")&&!uri.getScheme().equals("http"))continue;
                Song result=new Song();result.url=address.replaceFirst("^http://","https://");result.trial=item.optJSONObject("freeTrialInfo")!=null;
                if(!result.trial)return result;preview=result;
            }
        }
        if(preview!=null)return preview;throw new IOException("No playable audio (login, membership or availability)");
    }
    JSONObject lyrics(long id)throws Exception{
        for(String endpoint:new String[]{"song/lyric/v1","song/lyric"})try{
            JSONObject result=request("https://music.163.com/api/"+endpoint+"?id="+id+"&cp=false&lv=-1&kv=-1&tv=-1&rv=-1&yv=-1&ytv=-1&yrv=-1",null).json;
            if(result.optInt("code")==200)return result;
        }catch(IOException ignored){}
        throw new IOException("Lyrics unavailable");
    }
}
