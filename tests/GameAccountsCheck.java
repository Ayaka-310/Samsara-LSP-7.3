package dev.samsara.menu;
import org.json.JSONObject;
import org.json.JSONArray;
import java.nio.file.Files;
import java.nio.file.Path;
import java.nio.charset.StandardCharsets;
import java.util.HashMap;
import java.util.Arrays;
import javax.crypto.KeyGenerator;
import javax.crypto.SecretKey;

public final class GameAccountsCheck {
    interface Checked {void run() throws Exception;}
    static int checks;
    static void check(boolean value,String message){if(!value)throw new AssertionError(message);checks++;}
    static void reject(Checked call,String message) throws Exception{try{call.run();}catch(Exception expected){checks++;return;}throw new AssertionError(message);}
    static JSONObject confirmed(String id,String token) throws Exception {
        return new JSONObject().put("app_id","test-app").put("client_type",2).put("status","Confirmed")
            .put("user_info",new JSONObject().put("aid",id).put("mid","test-mid-"+id))
            .put("tokens",new JSONArray().put(new JSONObject().put("token_type",1).put("token",token)));
    }
    static JSONObject archive(String id,String token) throws Exception {
        return new JSONObject().put("schema",1).put("appId","test-app").put("client","2").put("confirmed",confirmed(id,token))
            .put("created",new JSONObject().put("ticket","fixture-ticket")).put("verifiedAccount",new JSONObject().put("fixture","retained"));
    }
    public static void main(String[] args) throws Exception {
        check(GameLoginProtocol.endpoint("https://passport-api.mihoyo.com","createQRLogin").toString().equals("https://passport-api.mihoyo.com/account/ma-cn-passport/app/createQRLogin"),"official endpoint");
        for(String bad:new String[]{"http://passport-api.mihoyo.com","https://passport-api.mihoyo.com.evil.test","https://passport-api.mihoyo.com@evil.test","https://passport-api.mihoyo.com:444","https://passport-api.mihoyo.com/path","https://passport-api.mihoyo.com?x=1","https://passport-api.mihoyo.com#x"})reject(()->GameLoginProtocol.endpoint(bad,"createQRLogin"),"unexpected endpoint");
        reject(()->GameLoginProtocol.endpoint("https://passport-api.mihoyo.com","other"),"unknown operation");
        String ticket="abcdefgh_123",url="https://user.mihoyo.com/login-platform/mobile.html?tk="+ticket+"&token_types=1#/login/qr";
        JSONObject created=new JSONObject().put("url",url).put("ticket",ticket);
        check(GameLoginProtocol.ticket(created).equals(ticket),"QR session binding");
        for(String bad:new String[]{url.replace(ticket,"wrong_ticket"),url.replace("token_types=1","token_types=16"),url.replace("user.mihoyo.com","evil.test"),url.replace("#/login/qr","&tk=duplicate#/login/qr")})reject(()->GameLoginProtocol.ticket(new JSONObject().put("ticket",ticket).put("url",bad)),"wrong QR rejected");
        HashMap<String,String> headers=new HashMap<>();headers.put("x-rpc-device_id","device");headers.put("x-rpc-device_fp","fingerprint");headers.put("x-rpc-app_id","test-app");headers.put("x-rpc-game_biz","hk4e_cn");headers.put("x-rpc-client_type","2");headers.put("Cookie","must-not-forward");
        check(!GameLoginProtocol.headers(headers,"device","test-app").containsKey("Cookie"),"unrelated headers excluded");
        reject(()->GameLoginProtocol.headers(headers,"other-device","test-app"),"device binding");
        HashMap<String,String> injected=new HashMap<>(headers);injected.put("x-rpc-test","x\r\nCookie: leaked");reject(()->GameLoginProtocol.headers(injected,"device","test-app"),"header injection");
        JSONObject confirmed=confirmed("12345","fixture-secret-token");
        GameLoginProtocol.Credential credential=GameLoginProtocol.credential(confirmed,"test-app","2");
        check(credential.aid.equals("12345")&&!credential.toString().contains("fixture-secret"),"credential parsed and diagnostic redacted");
        reject(()->GameLoginProtocol.credential(confirmed,"other-app","2"),"wrong application");
        reject(()->GameLoginProtocol.credential(confirmed,"test-app","3"),"wrong client");
        reject(()->GameLoginProtocol.credential(new JSONObject(confirmed.toString()).put("status","Scanned"),"test-app","2"),"unconfirmed credentials");
        JSONObject otherType=new JSONObject(confirmed.toString());otherType.getJSONArray("tokens").getJSONObject(0).put("token_type",16);reject(()->GameLoginProtocol.credential(otherType,"test-app","2"),"wrong credential type");
        JSONObject duplicate=new JSONObject(confirmed.toString());duplicate.getJSONArray("tokens").put(new JSONObject().put("token_type",1).put("token","second"));reject(()->GameLoginProtocol.credential(duplicate,"test-app","2"),"ambiguous tokens");
        for(String bad:new String[]{"","0","-1","1e3","2147483648","123\n"})reject(()->new GameLoginProtocol.Credential(bad,"mid","token"),"invalid account ID");
        for(String bad:new String[]{""," ","token\n","x".repeat(8193)})reject(()->new GameLoginProtocol.Credential("123","mid",bad),"invalid token");
        for(int code:new int[]{-3501,-3505,-3506,-3504})reject(()->GameLoginProtocol.data(new JSONObject().put("retcode",code)),"server rejection");
        JSONObject archive=archive("12345","fixture-secret-token");
        check(GameLoginProtocol.stored(archive,"test-app","2").token.equals("fixture-secret-token"),"confirmed token restore");
        archive.put("verifiedCredential",new JSONObject().put("aid","12345").put("mid","test-mid-12345").put("token","rotated-session-token").put("tokenType",1));
        check(GameLoginProtocol.stored(archive,"test-app","2").token.equals("rotated-session-token"),"SDK refreshed token preferred");
        JSONObject mismatched=new JSONObject(archive.toString());mismatched.getJSONObject("verifiedCredential").put("aid","56789");reject(()->GameLoginProtocol.stored(mismatched,"test-app","2"),"rotation cannot change identity");
        Path directory=Files.createTempDirectory("zako-account-test-");Path file=directory.resolve("accounts.bin");
        KeyGenerator generator=KeyGenerator.getInstance("AES");generator.init(256);SecretKey key=generator.generateKey();
        try{
            GameAccountStore store=new GameAccountStore(file.toFile(),key);
            check(store.list().length()==0,"empty private store");
            store.save(credential,archive);byte[] first=Files.readAllBytes(file);
            check(!new String(first,StandardCharsets.ISO_8859_1).contains("fixture-secret-token")&&!new String(first,StandardCharsets.ISO_8859_1).contains("rotated-session-token"),"credentials not plaintext on disk");
            JSONObject loaded=store.get("12345");check(loaded.toString().equals(archive.toString()),"entire QR/SDK archive preserved");
            check(GameLoginProtocol.stored(loaded,"test-app","2").token.equals("rotated-session-token"),"saved credential reuse");
            store.rename("12345","zako 账号 \"A\"");check(store.list().getJSONObject(0).getString("label").equals("zako 账号 \"A\""),"Unicode label preserved");
            check(!store.list().toString().contains("token"),"account list omits secrets");
            store.save(credential,archive);check(store.list().length()==1,"rescan updates existing account");check(!Arrays.equals(first,Files.readAllBytes(file)),"random nonce for each write");
            check(store.list().getJSONObject(0).getString("label").equals("zako 账号 \"A\""),"rescan keeps label");
            byte[] valid=Files.readAllBytes(file),tampered=valid.clone();tampered[tampered.length-1]^=1;Files.write(file,tampered);
            reject(()->store.get("12345"),"GCM detects tampering");reject(()->store.save(credential,archive),"corruption is not overwritten");check(Arrays.equals(Files.readAllBytes(file),tampered),"failed read/write retains original bytes");
            Files.write(file,valid);GameAccountStore wrongKey=new GameAccountStore(file.toFile(),generator.generateKey());reject(()->wrongKey.get("12345"),"different key rejected");
            for(int i=1;i<20;i++){String id=Integer.toString(20000+i);JSONObject next=archive(id,"token-"+id);store.save(GameLoginProtocol.stored(next,"test-app","2"),next);}
            check(store.list().length()==20,"multiple saved accounts");JSONObject extra=archive("30000","extra-token");reject(()->store.save(GameLoginProtocol.stored(extra,"test-app","2"),extra),"bounded account count");
            store.delete("12345");reject(()->store.get("12345"),"deleted credential unavailable");
            JSONArray remaining=store.list();for(int i=0;i<remaining.length();i++)store.delete(remaining.getJSONObject(i).getString("aid"));check(!Files.exists(file),"last-account deletion removes encrypted file");
            check(!Files.exists(directory.resolve("accounts.bin.tmp")),"no plaintext or temporary files left");
        }finally{Files.deleteIfExists(file);Files.deleteIfExists(directory.resolve("accounts.bin.tmp"));Files.delete(directory);}
        System.out.println("PASS "+checks+" game QR protocol/account-store checks; no account or network access");
    }
}
