package dev.samsara.menu;

import java.util.*;
import java.io.*;
public final class MusicLyricsCheck {
    private static void check(boolean value,String description){if(!value)throw new AssertionError(description);System.out.println("PASS "+description);}
    public static void main(String[] args)throws Exception{
        List<MusicLyrics.Line> lrc=MusicLyrics.parse("[offset:100]\n[00:01.5][00:02.125]你好\n[00:04]下一句",false);
        check(lrc.size()==3&&lrc.get(0).time==1600&&lrc.get(1).time==2225,"fractional timestamps, repeated tags and file offset");
        check(MusicLyrics.index(lrc,1599)==-1&&MusicLyrics.index(lrc,2225)==1&&MusicLyrics.index(lrc,4100)==2,"seek selects the exact current lyric boundary");
        List<MusicLyrics.Line> yrc=MusicLyrics.parse("[1000,1000](1000,400,0)你(1400,600,0)好",true);
        check(yrc.size()==1&&yrc.get(0).text.equals("你好"),"YRC words preserve complete Unicode lyrics");
        check(Math.abs(MusicLyrics.progress(yrc.get(0),1200)-.25f)<.001f&&MusicLyrics.progress(yrc.get(0),2000)==1,"word highlighting tracks actual playback time");
        check(MusicLyrics.parse("bad\n[9999999999999999999999,1](1,1,0)x",true).isEmpty(),"malformed or overflowing lyric timestamps are rejected");
        check(MusicLyrics.parse("",false).isEmpty()&&MusicLyrics.index(Collections.emptyList(),0)==-1,"instrumental tracks have no invented lyrics");
        byte[] sample={1,2,3,4,5,6,7,8};ByteArrayOutputStream out=new ByteArrayOutputStream();
        MusicAudio.copy(new ByteArrayInputStream(sample),out,8,8,System.nanoTime()+1_000_000_000L,()->true,(current,total)->{});
        check(Arrays.equals(sample,out.toByteArray()),"audio cache preserves every received byte");
        boolean cancelled=false;try{MusicAudio.copy(new ByteArrayInputStream(sample),new ByteArrayOutputStream(),8,8,Long.MAX_VALUE,()->false,(current,total)->{});}catch(InterruptedIOException expected){cancelled=true;}
        check(cancelled,"switching or stopping cancels stale audio downloads");
        boolean truncated=false;try{MusicAudio.copy(new ByteArrayInputStream(sample),new ByteArrayOutputStream(),10,20,Long.MAX_VALUE,()->true,(current,total)->{});}catch(IOException expected){truncated=true;}
        check(truncated,"partial audio files cannot be handed to the player");
        boolean oversized=false;try{MusicAudio.copy(new ByteArrayInputStream(sample),new ByteArrayOutputStream(),8,4,Long.MAX_VALUE,()->true,(current,total)->{});}catch(IOException expected){oversized=true;}
        check(oversized,"audio cache enforces its size limit");
        if(args.length>0&&args[0].equals("--live")){
            NeteaseMusic api=new NeteaseMusic();List<NeteaseMusic.Track> tracks=api.search("晴天");
            check(!tracks.isEmpty()&&tracks.get(0).id>0,"live unauthenticated NetEase search returns real song metadata");
            org.json.JSONObject lyric=api.lyrics(tracks.get(0).id);
            check(lyric.optInt("code")==200,"live lyric API returns a successful response");
            NeteaseMusic.Song song=api.song(tracks.get(0).id);
            check(song.url.startsWith("https://"),"live playback resolver returns an HTTPS audio URL");
            check(MusicAudio.probe(song.url)>0,"live CDN transport returns audio bytes with the player's download headers");
            if(Arrays.asList(args).contains("--download")){
                File cache=File.createTempFile("samsara-audio-check-",".cache");
                try{
                    MusicAudio.download(song.url,cache,()->true,(current,total)->{});
                    check(cache.length()>1024&&cache.length()<=MusicAudio.LIMIT,"complete live audio downloads to a bounded regular file");
                    byte[] header=new byte[4096];int length;try(FileInputStream input=new FileInputStream(cache)){length=input.read(header);}
                    boolean media=length>12&&((header[0]=='I'&&header[1]=='D'&&header[2]=='3')||(header[0]=='f'&&header[1]=='L'&&header[2]=='a'&&header[3]=='C')||(header[4]=='f'&&header[5]=='t'&&header[6]=='y'&&header[7]=='p'));
                    for(int i=0;i<length-1&&!media;i++)media=(header[i]&255)==255&&(header[i+1]&224)==224;
                    check(media,"downloaded file has a recognizable audio container/frame header");
                    System.out.println("INFO full cache bytes="+cache.length()+"; no audio played");
                }finally{check(cache.delete(),"temporary live audio cache is removed after validation");}
            }else System.out.println("INFO verified an audio prefix; no full file cached or audio played; trial="+song.trial);
        }
    }
}
