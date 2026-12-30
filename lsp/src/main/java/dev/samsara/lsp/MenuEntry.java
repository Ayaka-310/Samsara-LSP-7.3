package dev.samsara.lsp;

import android.app.Application;
import android.app.Instrumentation;
import android.util.Log;
import dev.samsara.menu.OverlayController;
import dev.samsara.menu.GameAccounts;
import io.github.libxposed.api.XposedModule;

/** Modern libxposed entry; no legacy XposedBridge references. */
public final class MenuEntry extends XposedModule {
    private static final String[] HOSTS = {"com.miHoYo.Yuanshen", "com.miHoYo.Yuanshen.xiyu"};
    private static boolean host(String name) {
        if (name == null) return false;
        for (String host : HOSTS) if (name.equals(host) || name.startsWith(host + ":")) return true;
        return false;
    }
    private static boolean hostPackage(String name) {
        if (name == null) return false;
        for (String host : HOSTS) if (name.equals(host)) return true;
        return false;
    }
    private boolean targetProcess, installed;
    @Override public void onModuleLoaded(ModuleLoadedParam param) {
        targetProcess = host(param.getProcessName());
        if (targetProcess) log(Log.INFO, "Samsara", "Modern module loaded: " + getFrameworkName()
                + " " + getFrameworkVersion() + "; API=" + getApiVersion());
    }
    @Override public void onPackageReady(PackageReadyParam param) {
        if (!targetProcess || installed || !hostPackage(param.getPackageName())) return;
        try {
            hook(Instrumentation.class.getDeclaredMethod("callApplicationOnCreate", Application.class))
                    .intercept(chain -> {
                        Application app = (Application) chain.getArg(0);
                        if (hostPackage(app.getPackageName())) {
                            try {
                                GameAccounts.install(app,(method,observer)->hook(method).intercept(loginChain->{
                                    Object result=loginChain.proceed();
                                    try{observer.accept(loginChain.getThisObject());}catch(Throwable ignored){}
                                    return result;
                                }));
                                app.registerActivityLifecycleCallbacks(new OverlayController(
                                        getModuleApplicationInfo(), (message, error) -> {
                                            if (error == null) log(Log.INFO, "Samsara", message);
                                            else log(Log.ERROR, "Samsara", message, error);
                                        }));
                                log(Log.INFO, "Samsara", "Activity callbacks registered for " + app.getPackageName());
                            } catch (Throwable error) {
                                log(Log.ERROR, "Samsara", "Cannot register overlay", error);
                            }
                        }
                        return chain.proceed();
                    });
            installed = true;
            log(Log.INFO, "Samsara", "Modern hook installed for " + param.getPackageName());
        } catch (Throwable error) {
            log(Log.ERROR, "Samsara", "Cannot install lifecycle hook", error);
        }
    }
}
