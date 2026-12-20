package com.example.homecontrol

// ----------------------------------------------------------------------------
// IMPORTS: the Android classes this screen uses (Bluetooth, UI, permissions,
// vibration, sound, JSON for saving the log).
// ----------------------------------------------------------------------------
import android.Manifest
import android.annotation.SuppressLint
import android.bluetooth.BluetoothDevice
import android.bluetooth.BluetoothManager
import android.bluetooth.BluetoothSocket
import android.content.pm.PackageManager
import android.graphics.Color
import android.media.AudioManager
import android.media.ToneGenerator
import android.os.Build
import android.os.Bundle
import android.os.VibrationEffect
import android.os.Vibrator
import android.os.VibratorManager
import android.view.View
import android.widget.ArrayAdapter
import android.widget.Button
import android.widget.EditText
import android.widget.ListView
import android.widget.TextView
import android.widget.Toast
import androidx.activity.result.contract.ActivityResultContracts
import androidx.appcompat.app.AlertDialog
import androidx.appcompat.app.AppCompatActivity
import androidx.appcompat.app.AppCompatDelegate
import androidx.core.content.ContextCompat
import androidx.core.view.ViewCompat
import androidx.core.view.WindowInsetsCompat
import org.json.JSONArray
import java.io.BufferedReader
import java.io.IOException
import java.io.InputStreamReader
import java.io.OutputStream
import java.text.SimpleDateFormat
import java.util.Date
import java.util.Locale
import java.util.UUID
import java.util.concurrent.Executors

/**
 * Home Appliances Control – Android app for the CSE322 TM4C123 project.
 *
 * Protocol (ASCII lines, 9600 baud, through the HC-05):
 *   App -> board : LAMP:1 / LAMP:0, PLUG:1 / PLUG:0, LIMIT:<int>, STATUS?
 *   Board -> app : TEMP:27.5, DOOR:OPEN / DOOR:CLOSED, ALARM:1 / ALARM:0, ACK:<command>
 *
 * Legend of the comments below:
 *   [NEW]     = code added for the "Status? -> print in the log" feature
 *   [CHANGED] = existing code that was modified
 *   no tag    = unchanged original code (just explained)
 */
class MainActivity : AppCompatActivity() {

    companion object {
        // Standard Serial Port Profile UUID – this is what the HC-05 speaks.
        private val SPP_UUID: UUID = UUID.fromString("00001101-0000-1000-8000-00805F9B34FB")

        // Name of the SharedPreferences file and the key where the log is saved.
        private const val PREFS = "home_control"
        private const val KEY_LOG = "door_log"

        // Colours used for the status texts.
        private val COLOR_OK = Color.parseColor("#4ADE80")      // green
        private val COLOR_WARN = Color.parseColor("#FBBF24")    // amber
        private val COLOR_ALARM = Color.parseColor("#F87171")   // red
        private val COLOR_MUTED = Color.parseColor("#9CA3AF")   // grey

        // [NEW] How many lines the board sends after "ACK:STATUS?"
        // (LAMP, PLUG, DOOR, TEMP, ALARM). Kept as a constant instead of a
        // magic number so you only change it in one place.
        private const val STATUS_REPLY_LINES = 5
    }

    // ---- Bluetooth ----
    private var socket: BluetoothSocket? = null      // the open connection to the HC-05
    private var output: OutputStream? = null         // stream used to write commands
    @Volatile private var connected = false          // @Volatile: read from several threads
    private val writer = Executors.newSingleThreadExecutor() // sends commands one by one, off the UI thread

    // ---- UI ----
    private lateinit var tvConnection: TextView
    private lateinit var btnConnect: Button
    private lateinit var tvTemp: TextView
    private lateinit var tvLimit: TextView
    private lateinit var tvAlarm: TextView
    private lateinit var tvDoor: TextView
    private lateinit var tvLamp: TextView
    private lateinit var tvPlug: TextView
    private lateinit var etLimit: EditText
    private lateinit var logAdapter: ArrayAdapter<String>
    private val doorLog = mutableListOf<String>()    // the list shown in the log ListView

    // ---- State ----
    private var alarmActive = false                  // avoids showing the alarm dialog again and again
    private var statusLinesLeft = 0                  // > 0 while reading the reply to STATUS?
    private var toneGenerator: ToneGenerator? = null
    private val timeFmt = SimpleDateFormat("yyyy-MM-dd HH:mm:ss", Locale.getDefault())

    // [NEW] true only when the USER pressed the Status? button. The automatic
    // STATUS? sent right after connecting keeps this false, so it is NOT logged.
    private var logNextStatus = false

    // [NEW] Collects the lines of one status reply so we can write them to the
    // log together as one block (same timestamp, readable top to bottom).
    private val statusBlock = mutableListOf<String>()

    // Asks for the Bluetooth permission; if granted, opens the device picker.
    private val permissionLauncher = registerForActivityResult(
        ActivityResultContracts.RequestMultiplePermissions()
    ) { result ->
        if (result.values.all { it }) showDevicePicker()
        else toast("Allow the Nearby devices permission to connect to the HC-05")
    }

    // =====================================================================
    // Lifecycle
    // =====================================================================
    override fun onCreate(savedInstanceState: Bundle?) {
        // Force dark mode (must be called before super.onCreate).
        AppCompatDelegate.setDefaultNightMode(AppCompatDelegate.MODE_NIGHT_YES)
        super.onCreate(savedInstanceState)
        setContentView(R.layout.activity_main)

        // Keep content clear of the status / navigation bars (needed on Android 15+)
        val root = findViewById<View>(R.id.main)
        val basePad = (16 * resources.displayMetrics.density).toInt()
        ViewCompat.setOnApplyWindowInsetsListener(root) { v, insets ->
            val bars = insets.getInsets(WindowInsetsCompat.Type.systemBars())
            v.setPadding(basePad + bars.left, basePad + bars.top, basePad + bars.right, basePad + bars.bottom)
            insets
        }

        // Link the Kotlin variables to the views in activity_main.xml
        tvConnection = findViewById(R.id.tvConnection)
        btnConnect = findViewById(R.id.btnConnect)
        tvTemp = findViewById(R.id.tvTemp)
        tvLimit = findViewById(R.id.tvLimit)
        tvAlarm = findViewById(R.id.tvAlarm)
        tvDoor = findViewById(R.id.tvDoor)
        tvLamp = findViewById(R.id.tvLamp)
        tvPlug = findViewById(R.id.tvPlug)
        etLimit = findViewById(R.id.etLimit)

        // Load the saved log and show it in the ListView
        loadDoorLog()
        logAdapter = ArrayAdapter(this, android.R.layout.simple_list_item_1, doorLog)
        val lvLog = findViewById<ListView>(R.id.lvLog)
        lvLog.adapter = logAdapter
        lvLog.emptyView = findViewById(R.id.tvLogEmpty)

        // Each button sends one command to the board
        btnConnect.setOnClickListener { onConnectClicked() }
        findViewById<Button>(R.id.btnLampOn).setOnClickListener { send("LAMP:1") }
        findViewById<Button>(R.id.btnLampOff).setOnClickListener { send("LAMP:0") }
        findViewById<Button>(R.id.btnPlugOn).setOnClickListener { send("PLUG:1") }
        findViewById<Button>(R.id.btnPlugOff).setOnClickListener { send("PLUG:0") }
        findViewById<Button>(R.id.btnSetLimit).setOnClickListener { onSetLimit() }

        // [CHANGED] Before: findViewById<Button>(R.id.btnStatus).setOnClickListener { send("STATUS?") }
        // Now we also raise the "log it" flag. We check `connected` first so the
        // flag is not left on when nothing was actually sent.
        findViewById<Button>(R.id.btnStatus).setOnClickListener {
            if (!connected) {
                toast("Not connected to the board")
                return@setOnClickListener
            }
            logNextStatus = true      // [NEW] the next status reply must go into the log
            send("STATUS?")
        }

        findViewById<Button>(R.id.btnClearLog).setOnClickListener { confirmClearLog() }

        setConnectionUi("Not connected", false)
    }

    override fun onDestroy() {
        super.onDestroy()
        connected = false
        closeQuietly(socket)        // close the Bluetooth connection
        writer.shutdownNow()        // stop the sending thread
        toneGenerator?.release()    // free the sound resource
    }

    // =====================================================================
    // Connecting
    // =====================================================================

    // Connect button: disconnects if connected, otherwise checks permission and picks a device.
    private fun onConnectClicked() {
        if (connected) {
            disconnect("Disconnected")
            return
        }
        // Android 12+ requires the runtime permission BLUETOOTH_CONNECT
        if (Build.VERSION.SDK_INT >= Build.VERSION_CODES.S &&
            ContextCompat.checkSelfPermission(this, Manifest.permission.BLUETOOTH_CONNECT)
            != PackageManager.PERMISSION_GRANTED
        ) {
            permissionLauncher.launch(arrayOf(Manifest.permission.BLUETOOTH_CONNECT))
            return
        }
        showDevicePicker()
    }

    // Shows a dialog listing the PAIRED Bluetooth devices so you can choose the HC-05.
    @SuppressLint("MissingPermission")
    private fun showDevicePicker() {
        val adapter = getSystemService(BluetoothManager::class.java)?.adapter
        if (adapter == null) { toast("This phone has no Bluetooth"); return }
        if (!adapter.isEnabled) { toast("Turn Bluetooth on, then tap Connect again"); return }

        val devices = adapter.bondedDevices.toList()
        if (devices.isEmpty()) {
            toast("No paired devices. Pair the HC-05 in Android Bluetooth settings first (PIN 1234 or 0000)")
            return
        }
        val names = devices.map { "${it.name ?: "Unknown device"}\n${it.address}" }.toTypedArray()
        AlertDialog.Builder(this)
            .setTitle("Choose the HC-05")
            .setItems(names) { _, which -> connect(devices[which]) }
            .setNegativeButton("Cancel", null)
            .show()
    }

    // Opens the connection on a background thread (connecting blocks, so never on the UI thread).
    @SuppressLint("MissingPermission")
    private fun connect(device: BluetoothDevice) {
        val label = device.name ?: device.address
        setConnectionUi("Connecting to $label…", false)
        btnConnect.isEnabled = false

        Thread {
            val s = try {
                openSocket(device)
            } catch (e: IOException) {
                runOnUiThread {
                    btnConnect.isEnabled = true
                    setConnectionUi("Couldn't connect. Check the board is powered and try again.", false)
                }
                return@Thread
            }
            socket = s
            output = s.outputStream
            connected = true
            runOnUiThread {
                btnConnect.isEnabled = true
                setConnectionUi("Connected to $label", true)
            }
            // Automatic sync of lamp / plug / door / alarm with the board.
            // logNextStatus is false here, so this one is NOT written to the log.
            send("STATUS?")
            readLoop(s)   // keep reading until the connection ends
        }.start()
    }

    // Tries the secure RFCOMM socket first, then the insecure one as a fallback.
    @SuppressLint("MissingPermission")
    private fun openSocket(device: BluetoothDevice): BluetoothSocket {
        var s = device.createRfcommSocketToServiceRecord(SPP_UUID)
        try { s.connect(); return s } catch (_: IOException) { closeQuietly(s) }

        // Some phone + HC-05 combinations only accept the insecure variant
        s = device.createInsecureRfcommSocketToServiceRecord(SPP_UUID)
        try { s.connect(); return s } catch (e: IOException) { closeQuietly(s); throw e }
    }

    // Reads the board's messages line by line and hands each one to handleLine().
    private fun readLoop(s: BluetoothSocket) {
        try {
            val reader = BufferedReader(InputStreamReader(s.inputStream, Charsets.US_ASCII))
            while (true) {
                val line = reader.readLine() ?: break   // readLine handles \r\n, \n and \r
                val clean = line.trim()
                if (clean.isNotEmpty()) runOnUiThread { handleLine(clean) }
            }
        } catch (_: IOException) {
            // socket closed or out of range
        }
        if (connected) runOnUiThread { disconnect("Connection lost. Tap Connect to reconnect.") }
    }

    private fun disconnect(message: String) {
        connected = false
        closeQuietly(socket)
        socket = null
        output = null

        // [NEW] If the link drops in the middle of a status reply, reset the
        // status tracking. Otherwise the leftover flag would wrongly affect
        // the next connection.
        logNextStatus = false
        statusLinesLeft = 0
        statusBlock.clear()

        setConnectionUi(message, false)
    }

    // Sends one command ("<cmd>\n") to the board through the single-thread executor.
    private fun send(cmd: String) {
        if (!connected) {
            runOnUiThread { toast("Not connected to the board") }
            return
        }
        writer.execute {
            try {
                output?.write("$cmd\n".toByteArray(Charsets.US_ASCII))
                output?.flush()
            } catch (_: IOException) {
                runOnUiThread { disconnect("Connection lost while sending. Tap Connect to reconnect.") }
            }
        }
    }

    // =====================================================================
    // Protocol
    // =====================================================================

    // Called for every line received from the board.
    private fun handleLine(line: String) {
        // Is this line one of the 5 lines that follow ACK:STATUS?
        // (computed BEFORE decrementing, so the 5th line still counts as part of the reply)
        val partOfStatusReply = statusLinesLeft > 0
        if (partOfStatusReply) statusLinesLeft--

        when {
            // Start of a status reply: 5 lines follow
            line == "ACK:STATUS?" -> statusLinesLeft = STATUS_REPLY_LINES

            line.startsWith("TEMP:") ->
                line.substringAfter("TEMP:").toFloatOrNull()?.let {
                    tvTemp.text = String.format(Locale.US, "%.1f °C", it)
                }

            line == "DOOR:OPEN" || line == "DOOR:CLOSED" -> {
                val open = line == "DOOR:OPEN"
                tvDoor.text = if (open) "Open" else "Closed"
                tvDoor.setTextColor(if (open) COLOR_WARN else COLOR_OK)
                // A STATUS? reply only reports the state; it is not a new door event
                if (!partOfStatusReply) addDoorLog(if (open) "Door opened" else "Door closed")
            }

            line == "ALARM:1" -> setAlarm(true)
            line == "ALARM:0" -> setAlarm(false)

            line.startsWith("ACK:LAMP:") || line.startsWith("LAMP:") ->
                setOnOff(tvLamp, line.endsWith("1"))

            line.startsWith("ACK:PLUG:") || line.startsWith("PLUG:") ->
                setOnOff(tvPlug, line.endsWith("1"))

            line.startsWith("ACK:LIMIT:") ->
                tvLimit.text = "Alarm limit: ${line.substringAfter("ACK:LIMIT:")} °C"

            line == "Invalid command" -> toast("The board didn't accept that command")
        }

        // [NEW] ------------------------------------------------------------
        // After the screen has been updated by the `when` above, also copy the
        // status reply into the log, but ONLY if the user pressed Status?.
        // ------------------------------------------------------------------
        if (logNextStatus) {
            if (line == "ACK:STATUS?") {
                // Header line: start a fresh block
                statusBlock.clear()
                statusBlock.add("--- Status check ---")
            } else if (partOfStatusReply) {
                // One of the 5 data lines: turn it into readable text and keep it
                describeStatus(line)?.let { statusBlock.add(it) }

                // That was the last line of the reply: write the block and reset
                if (statusLinesLeft == 0) {
                    addLogBlock(statusBlock)
                    statusBlock.clear()
                    logNextStatus = false
                }
            }
        }
    }

    // [NEW] Converts a raw status line from the board into a friendly log text.
    // Returns null for lines we don't want in the log.
    private fun describeStatus(line: String): String? = when {
        line.startsWith("LAMP:")  -> "Lamp: ${if (line.endsWith("1")) "On" else "Off"}"
        line.startsWith("PLUG:")  -> "Plug: ${if (line.endsWith("1")) "On" else "Off"}"
        line.startsWith("DOOR:")  -> "Door: ${if (line.endsWith("OPEN")) "Open" else "Closed"}"
        line.startsWith("TEMP:")  -> "Temperature: ${line.substringAfter("TEMP:")} °C"
        line.startsWith("ALARM:") -> "Alarm: ${if (line.endsWith("1")) "Active" else "Off"}"
        else -> null
    }

    // Sets the On/Off text and its colour (green = on, grey = off).
    private fun setOnOff(tv: TextView, on: Boolean) {
        tv.text = if (on) "On" else "Off"
        tv.setTextColor(if (on) COLOR_OK else COLOR_MUTED)
    }

    // "Set limit" button: validates the number and sends LIMIT:<n>.
    private fun onSetLimit() {
        val value = etLimit.text.toString().trim().toIntOrNull()
        if (value == null) {
            toast("Enter a whole number, for example 30")
            return
        }
        send("LIMIT:$value")
        tvLimit.text = "Alarm limit: $value °C (waiting for the board…)"
    }

    // =====================================================================
    // Alarm
    // =====================================================================

    // Reacts only to CHANGES: the alert is shown when the alarm goes off -> on.
    private fun setAlarm(on: Boolean) {
        if (on && !alarmActive) {
            tvAlarm.visibility = View.VISIBLE
            tvTemp.setTextColor(COLOR_ALARM)     // [CHANGED] was Color.WHITE; now uses the (previously unused) red
            vibrate()
            beep()
            AlertDialog.Builder(this)
                .setTitle("Temperature above the limit")
                .setMessage("Current reading: ${tvTemp.text}")
                .setPositiveButton("OK", null)
                .show()
        } else if (!on) {
            tvAlarm.visibility = View.GONE
            tvTemp.setTextColor(Color.WHITE)     // [CHANGED] was Color.BLACK = invisible in forced dark mode
        }
        alarmActive = on
    }

    // Vibrates for 800 ms, using the right API for each Android version.
    private fun vibrate() {
        val vibrator: Vibrator? = if (Build.VERSION.SDK_INT >= Build.VERSION_CODES.S) {
            getSystemService(VibratorManager::class.java)?.defaultVibrator
        } else {
            @Suppress("DEPRECATION")
            getSystemService(VIBRATOR_SERVICE) as? Vibrator
        }
        if (Build.VERSION.SDK_INT >= Build.VERSION_CODES.O) {
            vibrator?.vibrate(VibrationEffect.createOneShot(800, VibrationEffect.DEFAULT_AMPLITUDE))
        } else {
            @Suppress("DEPRECATION")
            vibrator?.vibrate(800)
        }
    }

    // Plays an alert tone on the alarm stream for 1.5 s.
    private fun beep() {
        try {
            if (toneGenerator == null) toneGenerator = ToneGenerator(AudioManager.STREAM_ALARM, 100)
            toneGenerator?.startTone(ToneGenerator.TONE_CDMA_ALERT_CALL_GUARD, 1500)
        } catch (_: RuntimeException) {
            // some phones refuse ToneGenerator; vibration + dialog still alert the user
        }
    }

    // =====================================================================
    // Event log (saved on the phone, stamped with the phone's clock)
    // It now holds door events AND the status checks.
    // =====================================================================

    // Adds ONE entry at the top (newest first), refreshes the list and saves it.
    private fun addDoorLog(event: String) {
        doorLog.add(0, "${timeFmt.format(Date())}   $event")
        logAdapter.notifyDataSetChanged()
        saveDoorLog()
    }

    // [NEW] Adds SEVERAL lines at once, all with the same timestamp.
    // Because the list is "newest first", inserting the whole block at index 0
    // keeps the lines in their original order, so on screen you read:
    //   --- Status check ---
    //   Lamp: On
    //   Plug: Off
    //   Door: Closed
    //   Temperature: 27.5 °C
    //   Alarm: Off
    private fun addLogBlock(lines: List<String>) {
        val stamp = timeFmt.format(Date())
        val entries = lines.mapIndexed { i, text ->
            // Timestamp only on the header; other lines are indented to line up under it
            if (i == 0) "$stamp   $text" else "      $text"
        }
        doorLog.addAll(0, entries)
        logAdapter.notifyDataSetChanged()
        saveDoorLog()
    }

    // Reads the saved JSON array from SharedPreferences into the list.
    private fun loadDoorLog() {
        val json = getSharedPreferences(PREFS, MODE_PRIVATE).getString(KEY_LOG, "[]") ?: "[]"
        val arr = JSONArray(json)
        for (i in 0 until arr.length()) doorLog.add(arr.getString(i))
    }

    // Saves the list as a JSON array in SharedPreferences.
    private fun saveDoorLog() {
        getSharedPreferences(PREFS, MODE_PRIVATE).edit()
            .putString(KEY_LOG, JSONArray(doorLog).toString())
            .apply()
    }

    // Asks for confirmation, then clears the whole log.
    private fun confirmClearLog() {
        AlertDialog.Builder(this)
            .setTitle("Clear the event log?")                              // [CHANGED] wording: log is no longer door-only
            .setMessage("All saved log entries will be deleted from this phone.")
            .setPositiveButton("Clear log") { _, _ ->
                doorLog.clear()
                logAdapter.notifyDataSetChanged()
                saveDoorLog()
            }
            .setNegativeButton("Cancel", null)
            .show()
    }

    // =====================================================================
    // Helpers
    // =====================================================================

    // Updates the connection text/colour and flips the button between Connect and Disconnect.
    private fun setConnectionUi(text: String, isConnected: Boolean) {
        tvConnection.text = text
        tvConnection.setTextColor(if (isConnected) COLOR_OK else COLOR_MUTED)
        btnConnect.text = if (isConnected) "Disconnect" else "Connect"
    }

    // Closes a socket and ignores any error.
    private fun closeQuietly(s: BluetoothSocket?) {
        try { s?.close() } catch (_: IOException) { }
    }

    private fun toast(msg: String) = Toast.makeText(this, msg, Toast.LENGTH_LONG).show()
}