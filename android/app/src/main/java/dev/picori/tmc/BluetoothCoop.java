package dev.picori.tmc;

import android.app.Activity;
import android.app.AlertDialog;
import android.bluetooth.BluetoothAdapter;
import android.bluetooth.BluetoothDevice;
import android.bluetooth.BluetoothServerSocket;
import android.bluetooth.BluetoothSocket;
import android.os.Build;
import android.widget.Toast;

import java.io.DataInputStream;
import java.io.DataOutputStream;
import java.io.File;
import java.io.IOException;
import java.nio.file.Files;
import java.util.ArrayList;
import java.util.List;
import java.util.UUID;
import java.util.concurrent.LinkedBlockingQueue;
import java.util.concurrent.TimeUnit;

/**
 * Experimental two-phone co-op link. The host sends a copy of its save, then
 * both phones exchange one small packet of button presses per frame.
 */
final class BluetoothCoop {
    static final int IDLE = 0, WAITING = 1, HOST_READY = 2, GUEST_READY = 3, FAILED = 4;

    private static final UUID SERVICE = UUID.fromString("6f1c2b9e-4a53-4f0e-9d57-2a7c0b5e3d11");
    private static final String COOP_SAVE = "tmc_coop.sav";
    private static final int MAGIC = 0x544d4331;

    private static volatile int status = IDLE;
    private static volatile BluetoothSocket socket;
    private static volatile BluetoothServerSocket server;
    private static volatile DataOutputStream out;
    private static final LinkedBlockingQueue<Long> inbox = new LinkedBlockingQueue<>();

    static int status() {
        return status;
    }

    static void start(Activity activity, boolean host, String saveName) {
        stop();
        if (Build.VERSION.SDK_INT >= 31
                && activity.checkSelfPermission("android.permission.BLUETOOTH_CONNECT") != 0) {
            activity.requestPermissions(new String[] {"android.permission.BLUETOOTH_CONNECT"}, 7001);
            say(activity, "Allow Bluetooth, then tap the button again.");
            return;
        }
        BluetoothAdapter adapter = BluetoothAdapter.getDefaultAdapter();
        if (adapter == null || !adapter.isEnabled()) {
            say(activity, "Turn Bluetooth on first.");
            return;
        }
        if (host) {
            status = WAITING;
            new Thread(() -> host(activity, adapter, saveName)).start();
        } else {
            activity.runOnUiThread(() -> pick(activity, adapter));
        }
    }

    private static void say(Activity a, String text) {
        a.runOnUiThread(() -> Toast.makeText(a, text, Toast.LENGTH_LONG).show());
    }

    private static void pick(Activity activity, BluetoothAdapter adapter) {
        List<BluetoothDevice> devices = new ArrayList<>(adapter.getBondedDevices());
        if (devices.isEmpty()) {
            say(activity, "Pair the two phones in Android Bluetooth settings first.");
            return;
        }
        CharSequence[] names = new CharSequence[devices.size()];
        for (int i = 0; i < names.length; i++) {
            names[i] = devices.get(i).getName();
        }
        new AlertDialog.Builder(activity)
                .setTitle("Join which phone?")
                .setItems(names, (d, i) -> {
                    status = WAITING;
                    new Thread(() -> join(activity, devices.get(i))).start();
                })
                .show();
    }

    private static void host(Activity activity, BluetoothAdapter adapter, String saveName) {
        try {
            server = adapter.listenUsingRfcommWithServiceRecord("Picori co-op", SERVICE);
            say(activity, "Waiting for the other phone to join...");
            socket = server.accept();
            server.close();
            File dir = activity.getExternalFilesDir(null);
            File own = new File(dir, saveName);
            byte[] save = own.exists() ? Files.readAllBytes(own.toPath()) : new byte[0];
            writeCoopSave(dir, save);
            out = new DataOutputStream(socket.getOutputStream());
            out.writeInt(MAGIC);
            out.writeInt(save.length);
            out.write(save);
            out.flush();
            DataInputStream in = new DataInputStream(socket.getInputStream());
            if (in.readInt() != MAGIC) {
                throw new IOException("bad reply");
            }
            status = HOST_READY;
            read(in);
        } catch (Exception e) {
            fail(activity, e);
        }
    }

    private static void join(Activity activity, BluetoothDevice device) {
        try {
            socket = device.createRfcommSocketToServiceRecord(SERVICE);
            socket.connect();
            DataInputStream in = new DataInputStream(socket.getInputStream());
            if (in.readInt() != MAGIC) {
                throw new IOException("not a co-op host");
            }
            int length = in.readInt();
            if (length < 0 || length > 65536) {
                throw new IOException("bad save size");
            }
            byte[] save = new byte[length];
            in.readFully(save);
            writeCoopSave(activity.getExternalFilesDir(null), save);
            out = new DataOutputStream(socket.getOutputStream());
            out.writeInt(MAGIC);
            out.flush();
            status = GUEST_READY;
            read(in);
        } catch (Exception e) {
            fail(activity, e);
        }
    }

    private static void writeCoopSave(File dir, byte[] save) throws IOException {
        File file = new File(dir, COOP_SAVE);
        if (save.length == 0) {
            file.delete();
        } else {
            Files.write(file.toPath(), save);
        }
    }

    private static void read(DataInputStream in) throws IOException {
        while (true) {
            inbox.add(in.readLong());
        }
    }

    private static void fail(Activity activity, Exception e) {
        if (status != IDLE) {
            status = FAILED;
            say(activity, "Co-op connection ended: " + e.getMessage());
        }
    }

    static synchronized void send(long packet) {
        try {
            if (out != null) {
                out.writeLong(packet);
                out.flush();
            }
        } catch (IOException e) {
            status = FAILED;
        }
    }

    /** Next packet from the other phone, or -1 if none arrives in time. */
    static long receive(int timeoutMs) {
        try {
            Long packet = inbox.poll(timeoutMs, TimeUnit.MILLISECONDS);
            return packet == null ? -1 : packet;
        } catch (InterruptedException e) {
            return -1;
        }
    }

    static void stop() {
        status = IDLE;
        try {
            if (server != null) server.close();
            if (socket != null) socket.close();
        } catch (IOException ignored) {
        }
        server = null;
        socket = null;
        out = null;
        inbox.clear();
    }
}
