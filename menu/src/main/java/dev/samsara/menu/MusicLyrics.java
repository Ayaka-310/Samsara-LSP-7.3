// Android adaptation based on DangoMusic by Sorihiko, GPL-3.0; see NOTICE.
package dev.samsara.menu;

import java.util.*;
import java.util.regex.*;

final class MusicLyrics {
    static final class Word {
        final long time, duration;
        final String text;
        Word(long t,long d,String s){time=t;duration=Math.max(1,d);text=s;}
    }
    static final class Line {
        final long time;
        final String text;
        final List<Word> words;
        Line(long t,String s,List<Word> w){time=t;text=s;words=w;}
    }
    private static final Pattern LRC=Pattern.compile("\\[(\\d{1,3}):(\\d{1,2})(?:[.:](\\d{1,3}))?]");
    private static final Pattern YRC=Pattern.compile("^\\[(\\d+),(\\d+)](.*)$");
    private static final Pattern WORD=Pattern.compile("\\((\\d+),(\\d+),\\d+\\)([^()]*)");
    static List<Line> parse(String value,boolean yrc){
        List<Line> lines=new ArrayList<>();
        if(value==null||value.length()>1024*1024)return lines;
        long offset=0;
        Matcher off=Pattern.compile("\\[offset:([+-]?\\d+)]").matcher(value);
        if(off.find())try{offset=Long.parseLong(off.group(1));}catch(NumberFormatException ignored){}
        for(String raw:value.split("\\r?\\n")){
            if(lines.size()>=10000)break;
            try{
                if(yrc){
                    Matcher head=YRC.matcher(raw.trim());if(!head.matches())continue;
                    List<Word> words=new ArrayList<>();StringBuilder text=new StringBuilder();
                    Matcher part=WORD.matcher(head.group(3));
                    while(part.find()){String s=part.group(3);words.add(new Word(Long.parseLong(part.group(1))+offset,Long.parseLong(part.group(2)),s));text.append(s);}
                    if(!text.toString().trim().isEmpty())lines.add(new Line(Long.parseLong(head.group(1))+offset,text.toString().trim(),words));
                }else{
                    Matcher tags=LRC.matcher(raw);List<Long> times=new ArrayList<>();int end=0;
                    while(tags.find()&&tags.start()==end){
                        String frac=tags.group(3);long ms=frac==null?0:Long.parseLong((frac+"000").substring(0,3));
                        times.add(Long.parseLong(tags.group(1))*60000+Long.parseLong(tags.group(2))*1000+ms+offset);end=tags.end();
                    }
                    String text=raw.substring(end).trim();
                    for(long time:times)lines.add(new Line(time,text,Collections.emptyList()));
                }
            }catch(NumberFormatException ignored){}
        }
        lines.sort(Comparator.comparingLong(l->l.time));return lines;
    }
    static int index(List<Line> lines,long position){
        int lo=0,hi=lines.size();while(lo<hi){int mid=(lo+hi)>>>1;if(lines.get(mid).time<=position)lo=mid+1;else hi=mid;}return lo-1;
    }
    static float progress(Line line,long position){
        if(line.words.isEmpty())return 0;
        int total=line.text.codePointCount(0,line.text.length());float done=0;
        for(Word word:line.words){int count=word.text.codePointCount(0,word.text.length());done+=count*Math.max(0,Math.min(1,(position-word.time)/(float)word.duration));}
        return total==0?0:Math.max(0,Math.min(1,done/total));
    }
}
