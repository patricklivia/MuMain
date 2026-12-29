package com.eminence.mumobile;

import org.json.JSONArray;
import org.json.JSONException;
import org.json.JSONObject;

import java.io.ByteArrayOutputStream;
import java.io.DataInputStream;
import java.io.File;
import java.io.FileInputStream;
import java.io.FileOutputStream;
import java.io.IOException;
import java.io.InputStream;
import java.io.OutputStream;
import java.net.HttpURLConnection;
import java.net.URL;
import java.nio.charset.StandardCharsets;
import java.util.HashSet;
import java.util.LinkedHashMap;
import java.util.Locale;
import java.util.Map;
import java.util.Set;
import java.util.zip.CRC32;
import java.util.zip.DataFormatException;
import java.util.zip.Inflater;

/**
 * The item tables (Data/Items/Group07..12 and their Models).
 *
 * Until 1.4.0 the app carried its own full copy of these tables and wrote it over the downloaded ones
 * at every start, so the sets added later on the PC (Cavaleiros do Zodiaco, 294-319) had no model on
 * the phone and the body was invisible. Now the downloaded tables rule: {@link #restore} takes the
 * originals back out of the published Data.zip (only those files, with Range requests, not the whole
 * package) and {@link #addMissing} only adds items that the downloaded table does not have.
 */
final class ItemTables {
    /** The server does not answer Range requests: the package has to be downloaded whole. */
    static final class NoRangeException extends IOException {
        NoRangeException() {
            super("o servidor de arquivos nao aceita download parcial");
        }
    }

    private static final class Entry {
        int method;
        long crc;
        int packed;
        int size;
        long offset;
    }

    static final String[] TABLES = {
            "Group07_Helm.json", "Group08_Armor.json", "Group09_Pants.json",
            "Group10_Gloves.json", "Group11_Boots.json", "Group12_Wing.json",
    };

    private static final int MAX_DIRECTORY = 64 << 20;
    private static final int MAX_TABLE = 16 << 20;

    private ItemTables() {
    }

    /** Downloads the tables from the zip at {@code url} into {@code itemsDir}; all of them or none. */
    static void restore(String url, File itemsDir) throws IOException {
        long[] total = new long[1];
        range(url, 0, 0, total);
        long size = total[0];
        byte[] tail = range(url, Math.max(0, size - 65557), size - 1, total);
        int end = -1;
        for (int i = tail.length - 22; i >= 0; i--) {
            if (int32(tail, i) == 0x06054b50L) {
                end = i;
                break;
            }
        }
        if (end < 0) {
            throw new IOException("pacote de arquivos invalido");
        }
        long directorySize = int32(tail, end + 12);
        long directoryAt = int32(tail, end + 16);
        if (directorySize <= 0 || directorySize > MAX_DIRECTORY || directoryAt + directorySize > size) {
            throw new IOException("indice do pacote invalido");
        }
        Map<String, Entry> entries = find(range(url, directoryAt, directoryAt + directorySize - 1, total));

        Map<String, byte[]> files = new LinkedHashMap<>();
        for (String table : TABLES) {
            for (String name : new String[]{table, "Models/" + table}) {
                Entry entry = entries.get(("items/" + name).toLowerCase(Locale.ROOT));
                if (entry == null) {
                    throw new IOException("falta " + name + " no pacote");
                }
                files.put(name, read(url, entry, total));
            }
        }
        for (Map.Entry<String, byte[]> file : files.entrySet()) {
            write(new File(itemsDir, file.getKey()), file.getValue());
        }
    }

    /** Adds to {@code table} the items of {@code extra} whose number it does not have. */
    static int addMissing(File table, byte[] extra) throws IOException {
        if (!table.isFile()) {
            return 0;
        }
        try {
            Object root = parse(readFile(table));
            JSONArray items = items(root);
            JSONArray more = items(parse(extra));
            Set<Integer> known = new HashSet<>();
            for (int i = 0; i < items.length(); i++) {
                known.add(items.getJSONObject(i).getInt("number"));
            }
            int added = 0;
            for (int i = 0; i < more.length(); i++) {
                if (known.add(more.getJSONObject(i).getInt("number"))) {
                    items.put(more.getJSONObject(i));
                    added++;
                }
            }
            if (added > 0) {
                write(table, root.toString().getBytes(StandardCharsets.UTF_8));
            }
            return added;
        } catch (JSONException error) {
            throw new IOException("tabela de itens invalida: " + table.getName(), error);
        }
    }

    private static Object parse(byte[] data) throws JSONException {
        String text = new String(data, StandardCharsets.UTF_8);
        if (text.startsWith("\uFEFF")) {
            text = text.substring(1);
        }
        return text.trim().startsWith("[") ? new JSONArray(text) : new JSONObject(text);
    }

    private static JSONArray items(Object root) throws JSONException {
        if (root instanceof JSONArray) {
            return (JSONArray) root;
        }
        JSONObject object = (JSONObject) root;
        for (java.util.Iterator<String> keys = object.keys(); keys.hasNext(); ) {
            JSONArray array = object.optJSONArray(keys.next());
            if (array != null) {
                return array;
            }
        }
        throw new JSONException("no item list");
    }

    private static Map<String, Entry> find(byte[] directory) throws IOException {
        Map<String, Entry> found = new LinkedHashMap<>();
        int at = 0;
        while (at + 46 <= directory.length && int32(directory, at) == 0x02014b50L) {
            int nameLength = int16(directory, at + 28);
            if (at + 46 + nameLength > directory.length) {
                throw new IOException("indice do pacote cortado");
            }
            String name = new String(directory, at + 46, nameLength, StandardCharsets.UTF_8)
                    .replace('\\', '/').toLowerCase(Locale.ROOT);
            if (name.startsWith("data/")) {
                name = name.substring(5);
            }
            if (name.startsWith("items/")) {
                Entry entry = new Entry();
                entry.method = int16(directory, at + 10);
                entry.crc = int32(directory, at + 16);
                long packed = int32(directory, at + 20);
                long size = int32(directory, at + 24);
                if (packed <= MAX_TABLE && size <= MAX_TABLE) {
                    entry.packed = (int) packed;
                    entry.size = (int) size;
                    entry.offset = int32(directory, at + 42);
                    found.put(name, entry);
                }
            }
            at += 46 + nameLength + int16(directory, at + 30) + int16(directory, at + 32);
        }
        return found;
    }

    private static byte[] read(String url, Entry entry, long[] total) throws IOException {
        byte[] header = range(url, entry.offset, entry.offset + 29, total);
        if (int32(header, 0) != 0x04034b50L) {
            throw new IOException("arquivo do pacote invalido");
        }
        long start = entry.offset + 30 + int16(header, 26) + int16(header, 28);
        byte[] packed = range(url, start, start + entry.packed - 1, total);
        byte[] data = packed;
        if (entry.method == 8) {
            data = new byte[entry.size];
            Inflater inflater = new Inflater(true);
            try {
                inflater.setInput(packed);
                int done = 0;
                while (done < data.length) {
                    int read = inflater.inflate(data, done, data.length - done);
                    if (read == 0) {
                        break;
                    }
                    done += read;
                }
            } catch (DataFormatException error) {
                throw new IOException("arquivo do pacote corrompido", error);
            } finally {
                inflater.end();
            }
        } else if (entry.method != 0) {
            throw new IOException("compressao desconhecida no pacote");
        }
        CRC32 crc = new CRC32();
        crc.update(data);
        if (crc.getValue() != entry.crc) {
            throw new IOException("arquivo do pacote corrompido");
        }
        return data;
    }

    private static byte[] range(String url, long from, long to, long[] total) throws IOException {
        HttpURLConnection connection = (HttpURLConnection) new URL(url).openConnection();
        try {
            connection.setInstanceFollowRedirects(true);
            connection.setConnectTimeout(15000);
            connection.setReadTimeout(30000);
            connection.setRequestProperty("Accept-Encoding", "identity");
            connection.setRequestProperty("Range", "bytes=" + from + "-" + to);
            int code = connection.getResponseCode();
            if (code == 200) {
                throw new NoRangeException();
            }
            String contentRange = connection.getHeaderField("Content-Range");
            if (code != 206 || contentRange == null) {
                throw new IOException("servidor de arquivos respondeu " + code);
            }
            try {
                total[0] = Long.parseLong(contentRange.substring(contentRange.lastIndexOf('/') + 1).trim());
            } catch (NumberFormatException error) {
                throw new NoRangeException();
            }
            byte[] data = new byte[(int) (to - from + 1)];
            try (DataInputStream in = new DataInputStream(connection.getInputStream())) {
                in.readFully(data);
            }
            return data;
        } finally {
            connection.disconnect();
        }
    }

    private static byte[] readFile(File file) throws IOException {
        try (InputStream in = new FileInputStream(file)) {
            ByteArrayOutputStream out = new ByteArrayOutputStream();
            byte[] chunk = new byte[1 << 16];
            for (int read; (read = in.read(chunk)) > 0; ) {
                out.write(chunk, 0, read);
            }
            return out.toByteArray();
        }
    }

    /** Through a temporary file, so a closed app never leaves half a table. */
    private static void write(File target, byte[] data) throws IOException {
        File parent = target.getParentFile();
        if (parent != null) {
            //noinspection ResultOfMethodCallIgnored
            parent.mkdirs();
        }
        File temporary = new File(target.getPath() + ".novo");
        try (OutputStream out = new FileOutputStream(temporary)) {
            out.write(data);
        }
        if (!temporary.renameTo(target)) {
            throw new IOException("nao consegui gravar " + target.getName());
        }
    }

    private static int int16(byte[] data, int at) {
        return (data[at] & 0xFF) | (data[at + 1] & 0xFF) << 8;
    }

    private static long int32(byte[] data, int at) {
        return int16(data, at) | (long) int16(data, at + 2) << 16;
    }
}
