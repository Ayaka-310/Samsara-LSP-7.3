package dev.samsara.menu;

import android.content.Context;
import android.security.keystore.KeyGenParameterSpec;
import android.security.keystore.KeyProperties;
import java.io.File;
import java.nio.file.Files;
import java.nio.file.StandardCopyOption;
import java.security.KeyStore;
import java.util.Arrays;
import javax.crypto.Cipher;
import javax.crypto.KeyGenerator;
import javax.crypto.SecretKey;
import javax.crypto.spec.GCMParameterSpec;
import org.json.JSONArray;
import org.json.JSONObject;
import java.nio.charset.StandardCharsets;

final class GameAccountStore {
    static final int MAX_FILE=3*1024*1024,MAX_RECORD=160*1024,MAX_ACCOUNTS=20;
    static final byte[] MAGIC={'Z','A','K','O',1};
    private final File file;
    private final SecretKey key;
    GameAccountStore(Context context) throws Exception {
        this(new File(context.getNoBackupFilesDir(),"zako-game-accounts.bin"),androidKey());
    }
    GameAccountStore(File file,SecretKey key){this.file=file;this.key=key;}
    private static SecretKey androidKey() throws Exception {
        String alias="dev.samsara.game-accounts.v1";
        KeyStore store=KeyStore.getInstance("AndroidKeyStore");store.load(null);
        if(store.containsAlias(alias))return (SecretKey)store.getKey(alias,null);
        KeyGenerator generator=KeyGenerator.getInstance(KeyProperties.KEY_ALGORITHM_AES,"AndroidKeyStore");
        generator.init(new KeyGenParameterSpec.Builder(alias,KeyProperties.PURPOSE_ENCRYPT|KeyProperties.PURPOSE_DECRYPT)
                .setBlockModes(KeyProperties.BLOCK_MODE_GCM).setEncryptionPaddings(KeyProperties.ENCRYPTION_PADDING_NONE).setKeySize(256).build());
        return generator.generateKey();
    }
    private JSONObject load() throws Exception {
        if(!file.exists())return new JSONObject().put("version",1).put("accounts",new JSONArray());
        long size=file.length();if(size<34||size>MAX_FILE)throw new Exception("Invalid encrypted account store");
        byte[] bytes=Files.readAllBytes(file.toPath());
        if(!Arrays.equals(MAGIC,Arrays.copyOf(bytes,MAGIC.length)))throw new Exception("Unsupported account store");
        Cipher cipher=Cipher.getInstance("AES/GCM/NoPadding");cipher.init(Cipher.DECRYPT_MODE,key,new GCMParameterSpec(128,Arrays.copyOfRange(bytes,5,17)));cipher.updateAAD(MAGIC);
        byte[] plain=cipher.doFinal(bytes,17,bytes.length-17);
        try{
            JSONObject result=new JSONObject(new String(plain,StandardCharsets.UTF_8));
            if(result.optInt("version")!=1||result.getJSONArray("accounts").length()>MAX_ACCOUNTS)throw new Exception("Unsupported account store");
            return result;
        }finally{Arrays.fill(plain,(byte)0);}
    }
    private void write(JSONObject data) throws Exception {
        byte[] plain=data.toString().getBytes(StandardCharsets.UTF_8);
        if(plain.length>MAX_FILE-64)throw new Exception("Account store is full");
        byte[] bytes;
        try{
            Cipher cipher=Cipher.getInstance("AES/GCM/NoPadding");cipher.init(Cipher.ENCRYPT_MODE,key);cipher.updateAAD(MAGIC);
            byte[] encrypted=cipher.doFinal(plain),nonce=cipher.getIV();
            if(nonce.length!=12)throw new Exception("Unexpected encryption nonce");
            bytes=new byte[17+encrypted.length];System.arraycopy(MAGIC,0,bytes,0,5);System.arraycopy(nonce,0,bytes,5,12);System.arraycopy(encrypted,0,bytes,17,encrypted.length);
        }finally{Arrays.fill(plain,(byte)0);}
        File parent=file.getParentFile();if(!parent.isDirectory()&&!parent.mkdirs())throw new Exception("Cannot create private account store");
        File temp=new File(parent,file.getName()+".tmp");
        try{
            try(java.io.FileOutputStream output=new java.io.FileOutputStream(temp)){output.write(bytes);output.getFD().sync();}
            temp.setReadable(false,false);temp.setWritable(false,false);temp.setReadable(true,true);temp.setWritable(true,true);
            Files.move(temp.toPath(),file.toPath(),StandardCopyOption.ATOMIC_MOVE,StandardCopyOption.REPLACE_EXISTING);
        }finally{Files.deleteIfExists(temp.toPath());}
    }
    synchronized JSONArray list() throws Exception {
        JSONArray source=load().getJSONArray("accounts"),result=new JSONArray();
        for(int i=0;i<source.length();i++){
            JSONObject item=source.getJSONObject(i);
            result.put(new JSONObject().put("aid",item.getString("aid")).put("label",item.optString("label",item.getString("aid"))).put("updated",item.optLong("updated")));
        }
        return result;
    }
    synchronized JSONObject get(String aid) throws Exception {
        JSONArray source=load().getJSONArray("accounts");
        for(int i=0;i<source.length();i++)if(aid.equals(source.getJSONObject(i).optString("aid")))return source.getJSONObject(i).getJSONObject("archive");
        throw new Exception("Saved account not found");
    }
    synchronized void save(GameLoginProtocol.Credential credential,JSONObject archive) throws Exception {
        if(archive.toString().getBytes(StandardCharsets.UTF_8).length>MAX_RECORD)throw new Exception("Login archive too large");
        GameLoginProtocol.Credential parsed=GameLoginProtocol.stored(archive,archive.getString("appId"),archive.getString("client"));
        if(!parsed.aid.equals(credential.aid)||!parsed.mid.equals(credential.mid))throw new Exception("Account archive mismatch");
        JSONObject root=load();JSONArray items=root.getJSONArray("accounts");int index=-1;
        for(int i=0;i<items.length();i++)if(credential.aid.equals(items.getJSONObject(i).optString("aid")))index=i;
        if(index<0){if(items.length()>=MAX_ACCOUNTS)throw new Exception("Account limit reached (20)");index=items.length();}
        String label=index<items.length()?items.getJSONObject(index).optString("label",credential.aid):credential.aid;
        items.put(index,new JSONObject().put("aid",credential.aid).put("label",label).put("updated",System.currentTimeMillis()).put("archive",archive));write(root);
    }
    synchronized void rename(String aid,String label) throws Exception {
        if(!GameLoginProtocol.safe(label,48)||label.isEmpty())throw new Exception("Invalid account label");
        JSONObject root=load();JSONArray items=root.getJSONArray("accounts");
        for(int i=0;i<items.length();i++)if(aid.equals(items.getJSONObject(i).optString("aid"))){items.getJSONObject(i).put("label",label);write(root);return;}
        throw new Exception("Saved account not found");
    }
    synchronized void delete(String aid) throws Exception {
        JSONObject root=load();JSONArray source=root.getJSONArray("accounts"),result=new JSONArray();
        for(int i=0;i<source.length();i++)if(!aid.equals(source.getJSONObject(i).optString("aid")))result.put(source.getJSONObject(i));
        if(result.length()==0){Files.deleteIfExists(file.toPath());return;}
        root.put("accounts",result);write(root);
    }
}
