package dev.samsara.menu;

import java.net.URI;
import java.net.URLDecoder;
import java.nio.charset.StandardCharsets;
import java.util.HashMap;
import java.util.Locale;
import java.util.Map;
import org.json.JSONArray;
import org.json.JSONObject;

final class GameLoginProtocol {
    static final int MAX_BYTES=65536;
    static final long LIFETIME=180000;
    static final String HOST="passport-api.mihoyo.com";
    static final class Failure extends Exception {
        Failure(String message){super(message);}
    }
    static final class Credential {
        final String aid,mid,token;
        Credential(String aid,String mid,String token) throws Failure {
            if(aid==null||!aid.matches("[1-9][0-9]{0,9}"))throw new Failure("Invalid account ID");
            try{if(Long.parseLong(aid)>Integer.MAX_VALUE)throw new Failure("Unsupported account ID");}catch(NumberFormatException e){throw new Failure("Invalid account ID");}
            if(!safe(mid,256)||!safe(token,8192)||mid.isEmpty()||token.isEmpty())throw new Failure("Invalid login credential");
            this.aid=aid;this.mid=mid;this.token=token;
        }
        @Override public String toString(){return "GameCredential[redacted]";}
    }
    static boolean safe(String text,int limit){
        if(text==null||text.length()>limit)return false;
        for(int i=0;i<text.length();i++)if(Character.isISOControl(text.charAt(i)))return false;
        return text.isEmpty()||!text.trim().isEmpty();
    }
    static String text(JSONObject data,String key,int limit) throws Exception {
        Object value=data.opt(key);
        if(!(value instanceof String)||!safe((String)value,limit))throw new Failure("Invalid response field: "+key);
        return (String)value;
    }
    static String number(Object value) throws Failure {
        if(!(value instanceof Integer||value instanceof Long||value instanceof String)||!value.toString().matches("-?(0|[1-9][0-9]{0,9})"))throw new Failure("Invalid response number");
        return value.toString();
    }
    static URI endpoint(String source,String operation) throws Exception {
        URI uri=new URI(source);
        if(!"https".equals(uri.getScheme())||!HOST.equals(uri.getHost())||uri.getUserInfo()!=null||uri.getRawQuery()!=null||uri.getFragment()!=null||(uri.getPort()!=-1&&uri.getPort()!=443)||!(uri.getPath().isEmpty()||uri.getPath().equals("/")))throw new Failure("Unsupported login service");
        if(!operation.equals("createQRLogin")&&!operation.equals("queryQRLoginStatus"))throw new Failure("Unsupported login operation");
        return uri.resolve("/account/ma-cn-passport/app/"+operation);
    }
    static JSONObject data(JSONObject reply) throws Exception {
        String code=number(reply.opt("retcode"));
        if(!code.equals("0")){
            if(code.equals("-3501"))throw new Failure("QR expired. Refresh to try again.");
            if(code.equals("-3505"))throw new Failure("Login cancelled on the scanning device.");
            if(code.equals("-3506"))throw new Failure("Complete the security check in the official login UI.");
            throw new Failure("Official QR service error ("+code+")");
        }
        return reply.getJSONObject("data");
    }
    static String ticket(JSONObject created) throws Exception {
        String ticket=text(created,"ticket",1024),url=text(created,"url",4096);
        if(!ticket.matches("[A-Za-z0-9_-]{8,1024}"))throw new Failure("Invalid QR ticket");
        URI uri=new URI(url);
        if(!"https".equals(uri.getScheme())||!"user.mihoyo.com".equals(uri.getHost())||uri.getUserInfo()!=null||(uri.getPort()!=-1&&uri.getPort()!=443)||!"/login-platform/mobile.html".equals(uri.getRawPath())||!"/login/qr".equals(uri.getRawFragment())||uri.getRawQuery()==null)throw new Failure("Unsupported QR URL");
        Map<String,String> params=new HashMap<>();
        for(String item:uri.getRawQuery().split("&")){
            String[] pair=item.split("=",2);String key=URLDecoder.decode(pair[0],"UTF-8"),value=URLDecoder.decode(pair.length>1?pair[1]:"","UTF-8");
            if(params.put(key,value)!=null)throw new Failure("Duplicate QR parameter");
        }
        if(!ticket.equals(params.get("tk"))||!"1".equals(params.get("token_types")))throw new Failure("QR ticket/type mismatch");
        return ticket;
    }
    static Map<String,String> headers(Map<?,?> source,String device,String appId) throws Exception {
        if(source==null||source.size()>64)throw new Failure("Game SDK headers unavailable");
        Map<String,String> result=new HashMap<>();
        for(Map.Entry<?,?> entry:source.entrySet()){
            if(!(entry.getKey() instanceof String)||!(entry.getValue() instanceof String))throw new Failure("Invalid SDK headers");
            String name=((String)entry.getKey()).toLowerCase(Locale.ROOT),value=(String)entry.getValue();
            if(!name.startsWith("x-rpc-"))continue;
            if(!name.matches("[a-z0-9_-]+")||!safe(value,2048)||result.put(name,value)!=null)throw new Failure("Invalid SDK headers");
        }
        if(device==null||device.isEmpty()||!device.equals(result.get("x-rpc-device_id"))||appId==null||appId.isEmpty()||!appId.equals(result.get("x-rpc-app_id"))||!"hk4e_cn".equals(result.get("x-rpc-game_biz")))throw new Failure("Game SDK context changed. Reopen login.");
        String client=result.get("x-rpc-client_type"),fp=result.get("x-rpc-device_fp");
        if(client==null||!client.matches("[1-9][0-9]*")||fp==null||fp.isEmpty())throw new Failure("Game device context is not ready");
        return result;
    }
    static String state(JSONObject result,String appId,String client) throws Exception {
        if(!appId.equals(text(result,"app_id",256))||!client.equals(number(result.opt("client_type"))))throw new Failure("QR does not match the current game SDK");
        String state=text(result,"status",32);
        if(!state.equals("Created")&&!state.equals("Scanned")&&!state.equals("Confirmed"))throw new Failure("QR expired or login cancelled");
        return state;
    }
    static Credential credential(JSONObject confirmed,String app,String client) throws Exception {
        if(!state(confirmed,app,client).equals("Confirmed"))throw new Failure("Confirm login on the scanning device first");
        JSONObject user=confirmed.getJSONObject("user_info");JSONArray tokens=confirmed.getJSONArray("tokens");
        if(tokens.length()!=1||!number(tokens.getJSONObject(0).opt("token_type")).equals("1"))throw new Failure("Passport session token missing");
        return new Credential(number(user.opt("aid")),text(user,"mid",256),text(tokens.getJSONObject(0),"token",8192));
    }
    static Credential stored(JSONObject archive,String app,String client) throws Exception {
        if(archive.optInt("schema")!=1||!app.equals(archive.optString("appId"))||!client.equals(archive.optString("client")))throw new Failure("Saved account belongs to a different SDK configuration");
        Credential original=credential(archive.getJSONObject("confirmed"),app,client);
        JSONObject verified=archive.optJSONObject("verifiedCredential");
        if(verified==null)return original;
        if(!"1".equals(number(verified.opt("tokenType"))))throw new Failure("Saved session token type mismatch");
        Credential current=new Credential(text(verified,"aid",20),text(verified,"mid",256),text(verified,"token",8192));
        if(!original.aid.equals(current.aid)||!original.mid.equals(current.mid))throw new Failure("Saved session identity mismatch");
        return current;
    }
    private GameLoginProtocol(){}
}
