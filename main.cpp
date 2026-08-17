/* main.cpp
 *
 * Starts a PID controller, and a TCP server thread that acts as a CAN simulator
 * The server listens for measurments, ignition state, and setpoint values from the outside world.
 * The PID controller uses these values to calculate a cooling level, which is printed to the console.
 */
#include <iostream>
#include <unistd.h>
#include "headers/pid.h"

#include <cstring>
#include <sys/socket.h>
#include <netinet/in.h>
#include <thread>
#include <atomic>
#include <string>
#include <cctype>



typedef enum {
    STATE_INIT = 0,
    STATE_SELF_TEST,
    STATE_IDLE,
    STATE_STARTING,
    STATE_RUNNING,
    STATE_POST_COOL,
    STATE_FAULT,
    STATE_EXIT
} SystemState;
float postCoolDurationMs = 3000.0f; // Duration for post-cooling in milliseconds
const float START_MARGIN = 2.0f;  // °C above setpoint before starting
const float STOP_MARGIN  = 2.0f;  // °C below setpoint before allowing IDLE



// Atomics needed for thread-safe communication between the main thread and the IPC_THREAD
std::atomic<float> setpoint{5.0f};     // Desired value
std::atomic<float> measurement{0.0f};  // Current value
std::atomic<bool> faultRecovery{false}; // Simulate a successful fault recovery
std::atomic<bool> ignition{true};
std::atomic<SystemState> state{STATE_INIT};



// Function to convert SystemState enum to a human-readable string for the printf statement
std::string GetStringStateName(SystemState state) {
    switch (state) {
        case STATE_INIT:      return "INIT";
        case STATE_SELF_TEST: return "SELF_TEST";
        case STATE_IDLE:      return "IDLE";
        case STATE_STARTING:  return "STARTING";
        case STATE_RUNNING:   return "RUNNING";
        case STATE_POST_COOL: return "POST_COOL";
        case STATE_FAULT:     return "FAULT";
        case STATE_EXIT:      return "EXIT";
        default:               return "UNKNOWN";
    }
}


bool selfTest() {
    return true; // Simulate a successful self-test
}

bool startupComplete() {
    return true; // Simulate that startup is complete
}

bool setCoolingLevel(float level) {
    return true; // Simulate successful setting of cooling level
}

// Text to print when the user sends "help" or an unrecognized command. It lists all available commands and their usage.
static const char *USAGE_TEXT =
    "Available commands:\n"
    "  SP, <value>    - Set setpoint, e.g. SP, 25\n"
    "  MEAS, <value>  - Set measurement, e.g. MEAS, 28\n"
    "  FR0            - Set fault recovery to 0 (false)\n"
    "  FR1            - Set fault recovery to 1 (true)\n"
    "  IGN0           - Set ignition to 0 (false)\n"
    "  IGN1           - Set ignition to 1 (true)\n"
    "  help           - Show this message\n";


// Trims leading and trailing whitespace from a string.
static std::string Trim(const std::string &s) {
    size_t start = s.find_first_not_of(" \t\r\n");
    if (start == std::string::npos) {
        return "";
    }
    size_t end = s.find_last_not_of(" \t\r\n");
    return s.substr(start, end - start + 1);
}

// Parses one line of the simple text command protocol and applies it to
// the shared atomics. Returns the text to send back to the client.
std::string HandleCommand(const std::string &rawLine) {
    std::string cmd = Trim(rawLine);

    size_t comma = cmd.find(',');
    if (comma != std::string::npos) {
        std::string key = Trim(cmd.substr(0, comma));
        std::string valueStr = Trim(cmd.substr(comma + 1));

        float value;
        try {
            value = std::stof(valueStr);
        } catch (const std::exception &) {
            return std::string("ERROR: invalid value\n") + USAGE_TEXT;
        }

        if (key == "SP") {
            setpoint = value;
            return "OK: setpoint set to " + std::to_string(value) + "\n";
        }
        if (key == "MEAS") {
            measurement = value;
            return "OK: measurement set to " + std::to_string(value) + "\n";
        }
        return std::string("ERROR: unknown command\n") + USAGE_TEXT;
    }

    if (cmd == "FR0") {
        faultRecovery = false;
        return "OK: faultRecovery set to 0\n";
    }
    if (cmd == "FR1") {
        faultRecovery = true;
        return "OK: faultRecovery set to 1\n";
    }
    if (cmd == "IGN0") {
        ignition = false;
        return "OK: ignition set to 0\n";
    }
    if (cmd == "IGN1") {
        ignition = true;
        return "OK: ignition set to 1\n";
    }
    if (cmd == "EXIT") {
        state = STATE_EXIT;
        return "Exiting\n";
    }

    // "help" and any unrecognized input both get the usage text.
    return USAGE_TEXT;
}

// This thread is to simulate CAN communication with a client over TCP/IP. It creates a server socket, listens for incoming connections.
// You can use packetsender: https://packetsender.com/download to send commands to this server. For example, to set the setpoint to 25, you can send "SP, 25", make sure the port is set to 5656 and the protocol is set to TCP. You can also send "MEAS, 28" to set the measurement to 28, or "FR1" to set faultRecovery to true, or "IGN0" to set ignition to false. The server will respond with an acknowledgment or an error message.
int IPC_THREAD() { 
    while (true) {    
        // 1. Create the listening socket (IPv4, TCP)
        int server_fd = socket(AF_INET, SOCK_STREAM, 0);
        if (server_fd < 0) {
            std::cerr << "Failed to create socket\n";
            break;
        }

        // 2. Allow immediate reuse of the port after server restarts
        int opt = 1;
        setsockopt(server_fd, SOL_SOCKET, SO_REUSEADDR, &opt, sizeof(opt));

        // 3. Define the server address configurations
        sockaddr_in address{};
        address.sin_family = AF_INET;
        address.sin_addr.s_addr = INADDR_ANY; // Listen on all network interfaces
        address.sin_port = htons(5656);       // Host-to-network short byte order

        // 4. Bind the socket to the port
        if (bind(server_fd, (struct sockaddr*)&address, sizeof(address)) < 0) {
            std::cerr << "Bind failed\n";
            close(server_fd);
            break;
        }

        // 5. Start listening for incoming connections (backlog queue size of 5)
        if (listen(server_fd, 5) < 0) {
            std::cerr << "Listen failed\n";
            close(server_fd);
            break;
        }

        std::cout << "Server listening on port 5656...\n";

        // 6. Accept a client connection (blocks thread until connection arrives)
        sockaddr_in client_address{};
        socklen_t client_len = sizeof(client_address);
        int client_fd = accept(server_fd, (struct sockaddr*)&client_address, &client_len);
        if (client_fd < 0) {
            std::cerr << "Accept failed\n";
            close(server_fd);
            break;
        }

        std::cout << "Client connected successfully!\n";

        // 7. Communication loop (Read and Echo data)
        char buffer[1024];
        while (true) {
            std::memset(buffer, 0, sizeof(buffer));
            ssize_t bytes_received = recv(client_fd, buffer, sizeof(buffer) - 1, 0);
            
            if (bytes_received <= 0) {
                std::cout << "Client disconnected or error occurred.\n";
                break;
            }

            std::cout << "Received: " << buffer << std::endl;

            std::string response = HandleCommand(std::string(buffer, bytes_received));
            send(client_fd, response.c_str(), response.size(), 0);
            if (state == STATE_EXIT) {
                return 0;
            }
        }

        // 8. Clean up resources
        close(client_fd);
        close(server_fd);
    }
        return 0;
}





int main(int argc, char *argv[]) {
    std::thread worker(IPC_THREAD);
    PIDController pid;
    pid.Kp = -1.0f;
    pid.Ki = -0.1f;
    pid.Kd = -0.05f;
    pid.tau = 0.02f;
    pid.limMin = -10.0f;
    pid.limMax = 10.0f;
    pid.T = 0.1f; // Sample time of 100ms
    PIDController_Init(&pid);
    
    float PID_output = 0.0f;
    long long postCoolEntryMs = 0; // Time when the system entered POST_COOL state

    // Argument parsing for setpoint, if provided. If not provided, the default setpoint of 5.0f is used.
    char arg[256];
    if (argc > 1) {
        snprintf(arg, sizeof(arg), "%s\n", argv[1]);
        std::string cmd = Trim(arg);
        size_t comma = cmd.find(',');
        if (comma != std::string::npos) {
            std::string key = Trim(cmd.substr(0, comma));
            std::string valueStr = Trim(cmd.substr(comma + 1));

            float value;
            try {
                value = std::stof(valueStr);
                if (key == "SP") {
                    setpoint = value;
                    printf("OK: setpoint set to %f\n", value);
                    } else {
                        printf("ERROR: No valid SP, using default SP value\n");
                    }
                } catch (const std::exception &) {
                    printf("ERROR: invalid SP Value, using default SP\n");
                }
        }

    } else {
        printf("No SP argument, using default SP value\n");
    }
    // Main control loop
    while (true) {
        // State machine handling
        switch (state) {
        case STATE_INIT:
            state = STATE_SELF_TEST;
            break;

        case STATE_SELF_TEST:
            if (selfTest()) {
                state = STATE_IDLE;
            } else {
                state = STATE_FAULT;
            }
            break;

        case STATE_IDLE:
            if (measurement > setpoint + START_MARGIN) {
                state = STATE_STARTING;
            } else {
                state = STATE_IDLE; // Stay in IDLE state
                setCoolingLevel(0.0f); // Ensure cooling is off in IDLE state
            }
            break;

        case STATE_STARTING:
            if (startupComplete()) {
                state = STATE_RUNNING;
            } else {
                state = STATE_FAULT;
            }
            break;

        case STATE_RUNNING:
            PID_output = PIDController_Update(&pid, setpoint, measurement);
            if (!setCoolingLevel(PID_output)) {
                state = STATE_FAULT;
            } else if (!ignition) {
                state = STATE_POST_COOL;
                postCoolEntryMs = (long long)time(NULL) * 1000; // Record the entry time in milliseconds
            }
            break;


        case STATE_POST_COOL:
            if (measurement < setpoint - STOP_MARGIN && (long long)time(NULL) * 1000 >= postCoolEntryMs + postCoolDurationMs) {
                state = STATE_IDLE;
                setCoolingLevel(0.0f); // Ensure cooling is off in IDLE state
                PIDController_Init(&pid); // Reset PID controller for next cycle
            }
            break;

        case STATE_FAULT:
            std::cerr << "System encountered a fault!" << std::endl;
            state = STATE_FAULT; // Stay in FAULT state
            if (faultRecovery) {
                state = STATE_INIT; // Attempt to recover and go back to INIT
                faultRecovery = false; // Reset fault recovery flag
            }
            break;
        case STATE_EXIT:
            worker.detach();
            return 0;
        }
        static SystemState lastState = state;
        static float lastSetpoint = setpoint, lastMeasurement = measurement, lastCooling = PID_output;
        bool changed = (state != lastState) || (setpoint != lastSetpoint) || (measurement != lastMeasurement) || (PID_output != lastCooling);
        if (changed) {
            printf("State=%s SetPoint=%.2f Measurement=%.2f Cooling=%.2f\n", GetStringStateName(state).c_str(), setpoint.load(), measurement.load(), PID_output);
            lastState = state; lastSetpoint = setpoint; lastMeasurement = measurement; lastCooling = PID_output;
        }

        usleep(100000); // Simulate a delay for the next loop iteration
    }
}