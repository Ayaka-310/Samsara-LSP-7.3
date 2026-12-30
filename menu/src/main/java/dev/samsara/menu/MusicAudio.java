package dev.samsara.menu;

import java.io.*;
import java.net.*;
import java.util.Locale;
import java.util.function.BooleanSupplier;

final class MusicAudio {
    static final long LIMIT=64L*1024*1024;
    interface Progress {void update(long current,long total);}
    private static HttpURLConnection connect(String address,boolean probe,long deadline)throws Exception{
        URI uri=new URI(address);
        for(int redirect=0;redirect<6;redirect++){
            if(System.nanoTime()>deadline)throw new SocketTimeoutException("Audio download timed out");
            if("http".equals(uri.getScheme())&&uri.getHost()!=null&&(uri.getHost().endsWith(".music.126.net")||uri.getHost().endsWith(".music.163.com")))uri=new URI(uri.toString().replaceFirst("^http://","https://"));
            if(!"https".equals(uri.getScheme())||uri.getHost()==null||uri.getUserInfo()!=null)throw new IOException("Invalid audio transport");
            HttpURLConnection connection=(HttpURLConnection)uri.toURL().openConnection();
            connection.setConnectTimeout(8000);connection.setReadTimeout(12000);connection.setInstanceFollowRedirects(false);
            connection.setRequestProperty("User-Agent","Mozilla/5.0 (Windows NT 10.0; Win64; x64) AppleWebKit/537.36 Chrome/124.0.0.0 Safari/537.36");
            connection.setRequestProperty("Referer","https://music.163.com/");connection.setRequestProperty("Accept","*/*");
            if(probe)connection.setRequestProperty("Range","bytes=0-1023");
            int code;
            try{code=connection.getResponseCode();}catch(Exception error){connection.disconnect();throw error;}
            if(code==301||code==302||code==303||code==307||code==308){String location=connection.getHeaderField("Location");connection.disconnect();if(location==null)throw new IOException("Audio redirect has no location");uri=uri.resolve(location);continue;}
            if(code!=200&&code!=206){connection.disconnect();throw new IOException("Audio download HTTP "+code);}
            String type=connection.getContentType();
            if(type!=null&&(type.toLowerCase(Locale.ROOT).startsWith("text/")||type.toLowerCase(Locale.ROOT).contains("json"))){connection.disconnect();throw new IOException("Audio server returned no audio");}
            return connection;
        }
        throw new IOException("Too many audio redirects");
    }
    static long copy(InputStream input,OutputStream output,long length,long limit,long deadline,BooleanSupplier current,Progress progress)throws Exception{
        if(length>limit)throw new IOException("Audio exceeds cache limit");
        byte[] buffer=new byte[32768];long count=0,reported=0;
        while(true){
            if(!current.getAsBoolean())throw new InterruptedIOException("Audio request cancelled");
            if(System.nanoTime()>deadline)throw new SocketTimeoutException("Audio download timed out");
            int size=input.read(buffer);if(size<0)break;
            if(count+size>limit)throw new IOException("Audio exceeds cache limit");
            output.write(buffer,0,size);count+=size;long now=System.nanoTime();
            if(now-reported>250_000_000L){reported=now;progress.update(count,length);}
        }
        if(count==0||(length>0&&count!=length))throw new IOException("Incomplete audio download");
        progress.update(count,length);return count;
    }
    static void download(String address,File file,BooleanSupplier current,Progress progress)throws Exception{
        long deadline=System.nanoTime()+90_000_000_000L;
        HttpURLConnection connection=connect(address,false,deadline);
        try(InputStream input=connection.getInputStream();FileOutputStream output=new FileOutputStream(file)){
            copy(input,output,connection.getContentLengthLong(),LIMIT,deadline,current,progress);output.getFD().sync();
        }finally{connection.disconnect();}
    }
    static int probe(String address)throws Exception{
        HttpURLConnection connection=connect(address,true,System.nanoTime()+30_000_000_000L);
        try(InputStream input=connection.getInputStream()){
            byte[] bytes=new byte[1024];int count=0,size;
            while(count<bytes.length&&(size=input.read(bytes,count,bytes.length-count))>0)count+=size;
            if(count==0)throw new IOException("Empty audio response");return count;
        }finally{connection.disconnect();}
    }
}
