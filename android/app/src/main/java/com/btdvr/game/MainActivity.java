package com.btdvr.game;

import android.app.Activity;
import android.app.AlertDialog;
import android.os.Bundle;
import android.webkit.WebView;
import android.webkit.WebViewClient;
import android.webkit.WebSettings;
import android.view.View;
import android.content.Intent;
import android.net.Uri;
import android.os.Handler;
import android.os.Looper;
import org.json.JSONObject;
import java.net.HttpURLConnection;
import java.net.URL;

public class MainActivity extends Activity {
    private WebView web;
    private static final String CURRENT_VERSION = "0.1.1";
    private static final String RELEASES_API = "https://api.github.com/repos/jacksonsmart1784-ship-it/BTD-VR/releases/latest";
    private static final String RELEASES_PAGE = "https://github.com/jacksonsmart1784-ship-it/BTD-VR/releases/latest";
    @Override public void onCreate(Bundle savedInstanceState) {
        super.onCreate(savedInstanceState);
        getWindow().getDecorView().setSystemUiVisibility(
            View.SYSTEM_UI_FLAG_FULLSCREEN | View.SYSTEM_UI_FLAG_HIDE_NAVIGATION |
            View.SYSTEM_UI_FLAG_IMMERSIVE_STICKY | View.SYSTEM_UI_FLAG_LAYOUT_STABLE |
            View.SYSTEM_UI_FLAG_LAYOUT_FULLSCREEN | View.SYSTEM_UI_FLAG_LAYOUT_HIDE_NAVIGATION);
        web = new WebView(this);
        WebSettings settings = web.getSettings();
        settings.setJavaScriptEnabled(true);
        settings.setDomStorageEnabled(true);
        settings.setMediaPlaybackRequiresUserGesture(false);
        settings.setSupportZoom(false);
        settings.setAllowFileAccess(true);
        web.setWebViewClient(new WebViewClient());
        setContentView(web);
        web.loadUrl("file:///android_asset/index.html");
        checkForUpdate();
    }

    private void checkForUpdate() {
        new Thread(() -> {
            HttpURLConnection connection = null;
            try {
                connection = (HttpURLConnection) new URL(RELEASES_API).openConnection();
                connection.setConnectTimeout(7000);
                connection.setReadTimeout(7000);
                connection.setRequestProperty("Accept", "application/vnd.github+json");
                connection.setRequestProperty("User-Agent", "BTD-VR-Updater");
                int status = connection.getResponseCode();
                if (status != 200) return;
                java.io.InputStream input = connection.getInputStream();
                java.io.ByteArrayOutputStream output = new java.io.ByteArrayOutputStream();
                byte[] buffer = new byte[4096];
                int n;
                while ((n = input.read(buffer)) != -1) output.write(buffer, 0, n);
                input.close();
                JSONObject release = new JSONObject(output.toString("UTF-8"));
                String tag = release.optString("tag_name", "").replace("v", "");
                if (isNewer(tag, CURRENT_VERSION)) {
                    String releaseUrl = release.optString("html_url", RELEASES_PAGE);
                    new Handler(Looper.getMainLooper()).post(() -> showUpdateDialog(tag, releaseUrl));
                }
            } catch (Exception ignored) {
                // Update check is optional; offline gameplay should continue normally.
            } finally {
                if (connection != null) connection.disconnect();
            }
        }).start();
    }

    private boolean isNewer(String remote, String current) {
        try {
            String[] r = remote.split("\\.");
            String[] c = current.split("\\.");
            for (int i = 0; i < Math.max(r.length, c.length); i++) {
                int rv = i < r.length ? Integer.parseInt(r[i]) : 0;
                int cv = i < c.length ? Integer.parseInt(c[i]) : 0;
                if (rv > cv) return true;
                if (rv < cv) return false;
            }
        } catch (Exception ignored) {}
        return false;
    }

    private void showUpdateDialog(String version, String url) {
        if (isFinishing()) return;
        new AlertDialog.Builder(this)
            .setTitle("BTD-VR update available")
            .setMessage("Version " + version + " is available. Open the release page to download and install it?")
            .setPositiveButton("Update", (dialog, which) -> {
                try { startActivity(new Intent(Intent.ACTION_VIEW, Uri.parse(url))); }
                catch (Exception ignored) {}
            })
            .setNegativeButton("Later", null)
            .show();
    }

    @Override public void onBackPressed() {
        if (web != null && web.canGoBack()) web.goBack(); else super.onBackPressed();
    }
}
