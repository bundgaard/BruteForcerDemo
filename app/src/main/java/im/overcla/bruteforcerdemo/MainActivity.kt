package im.overcla.bruteforcerdemo

import android.os.Bundle
import android.widget.Button
import android.widget.EditText
import android.widget.TextView
import android.widget.Toast
import androidx.activity.ComponentActivity
import androidx.activity.compose.setContent
import androidx.activity.enableEdgeToEdge
import androidx.compose.foundation.layout.Arrangement
import androidx.compose.foundation.layout.Column
import androidx.compose.foundation.layout.Spacer
import androidx.compose.foundation.layout.fillMaxSize
import androidx.compose.foundation.layout.fillMaxWidth
import androidx.compose.foundation.layout.height
import androidx.compose.foundation.layout.padding
import androidx.compose.material3.Button
import androidx.compose.material3.ButtonDefaults
import androidx.compose.material3.MaterialTheme
import androidx.compose.material3.OutlinedTextField
import androidx.compose.material3.Scaffold
import androidx.compose.material3.Text
import androidx.compose.runtime.Composable
import androidx.compose.runtime.LaunchedEffect
import androidx.compose.runtime.getValue
import androidx.compose.runtime.mutableStateOf
import androidx.compose.runtime.remember
import androidx.compose.runtime.setValue
import androidx.compose.ui.Alignment
import androidx.compose.ui.Modifier
import androidx.compose.ui.tooling.preview.Preview
import androidx.compose.ui.unit.dp
import androidx.compose.ui.unit.sp
import im.overcla.bruteforcerdemo.ui.theme.BruteForcerDemoTheme
import java.lang.annotation.Native

class MainActivity : ComponentActivity() {
    private lateinit var bruteforcer: NativeBruteforcer


    override fun onCreate(savedInstanceState: Bundle?) {
        super.onCreate(savedInstanceState)
        enableEdgeToEdge()

        bruteforcer = NativeBruteforcer()
        val fromNative = bruteforcer.testNative();
        Toast.makeText(this, fromNative, Toast.LENGTH_LONG).show();

        setContent {
            BruteForcerDemoTheme {
                Scaffold(modifier = Modifier.fillMaxSize()) { innerPadding ->
                    Screen(
                        bruteforcer = bruteforcer,
                        activity = this,
                        modifier = Modifier.padding(innerPadding)
                    )
                }
            }
        }

    }
}

@Composable
fun Screen(
    bruteforcer: NativeBruteforcer,
    modifier: Modifier = Modifier,
    activity: ComponentActivity? = null,

    ) {
    var isRunning by remember { mutableStateOf(false) }
    var targetPin by remember { mutableStateOf("9999") }
    var progressText by remember { mutableStateOf("Ready") }
    var statusText by remember { mutableStateOf("Status: Idle") }
    var rateText by remember { mutableStateOf("") }
    var etaText by remember { mutableStateOf("ETA") }

    Column(
        modifier = modifier
            .fillMaxSize()
            .padding(16.dp),
        horizontalAlignment = Alignment.CenterHorizontally,
        verticalArrangement = Arrangement.spacedBy(16.dp)
    ) {
        LaunchedEffect(isRunning) {
            if (!isRunning) {
                bruteforcer.stop();
            }
        }
        Text(
            text = "PIN Bruteforcer Demo",
            fontSize = 24.sp,
            modifier = Modifier.padding(bottom = 16.dp)
        )
        OutlinedTextField(
            value = targetPin,
            onValueChange = { newValue ->
                if (newValue.length <= 4 && newValue.all { it.isDigit() }) {
                    targetPin = newValue;
                }
            },
            label = { Text("Target PIN (0000-9999)") },
            enabled = !isRunning,
            modifier = Modifier.fillMaxWidth()
        )
        // Start button
        Button(
            onClick = {
                if (targetPin.length == 4) {
                    isRunning = true
                    statusText = "Status: Running..."

                    // Start bruteforce with callback
                    bruteforcer.startBruteforce(
                        0L,      // startRange
                        9999L,   // endRange
                        targetPin,
                        object : NativeBruteforcer.BruteforceCallback {
                            override fun onProgress(current: Long, total: Long, rate: Long) {
                                // Update progress - Compose will auto-update UI
                                activity?.runOnUiThread {
                                    progressText = "Trying: $current"
                                    rateText = "$rate/sec"
                                    etaText = ""
                                }

                            }

                            override fun onFound(result: String) {
                                // Found the match!
                                activity?.runOnUiThread {
                                    statusText = "Status: Found - $result"
                                    progressText = "Match found!"
                                    isRunning = false
                                }

                            }
                        }
                    )
                }
            },
            enabled = !isRunning && targetPin.length == 4,
            modifier = Modifier.fillMaxWidth()
        ) {
            Text("Start Bruteforce")
        }

        // Stop button
        Button(
            onClick = {
                isRunning = false
                statusText = "Status: Stopped"
                progressText = "Stopped by user"
            },
            enabled = isRunning,
            modifier = Modifier.fillMaxWidth(),
            colors = ButtonDefaults.buttonColors(
                containerColor = MaterialTheme.colorScheme.error
            )
        ) {
            Text("Stop")
        }

        Spacer(modifier = Modifier.height(24.dp))

        // Status display
        Text(
            text = statusText,
            fontSize = 18.sp,
            style = MaterialTheme.typography.titleMedium
        )

        // Progress display
        Text(
            text = progressText,
            fontSize = 16.sp,
            style = MaterialTheme.typography.bodyLarge
        )
        Text(
            text = rateText,
            fontSize = 16.sp,
            style = MaterialTheme.typography.titleMedium
        )
        Text(
            text = etaText,
            fontSize = 16.sp,
            style = MaterialTheme.typography.titleMedium
        )

    }
}

@Preview(showBackground = true)
@Composable
fun GreetingPreview() {
    BruteForcerDemoTheme {
        val mock = object : NativeBruteforcer() {}
        Screen(bruteforcer = mock)
    }
}