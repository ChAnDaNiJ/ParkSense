# ParkSense: IoT-Based Smart Parking Monitoring System

ParkSense is an IoT-based smart parking prototype designed to monitor parking-slot occupancy and provide real-time parking information through a web dashboard.

The system uses ESP32 microcontrollers connected to HC-SR04 ultrasonic sensors to detect vehicle presence. Sensor readings and parking-slot status are sent to Firebase Realtime Database over Wi-Fi. A web-based dashboard retrieves this information and displays parking availability, sensor readings, parking duration, and estimated charges.

## Project Overview

ParkSense monitors four parking slots using four ESP32-based sensor nodes.

### Key Features

- **Real-time occupancy monitoring:** Detects whether individual parking slots are occupied or available.
- **Ultrasonic distance sensing:** Uses HC-SR04 sensors to measure the distance to objects in each slot.
- **Occupancy confirmation:** Uses time-based confirmation to reduce false state transitions.
- **Cloud connectivity:** Sends sensor readings and device status to Firebase Realtime Database.
- **Web dashboard:** Displays the status of all four parking slots.
- **Parking duration:** Displays the elapsed time for occupied slots.
- **Estimated billing:** Calculates parking charges based on a configured hourly rate of ₹20.
- **QR code access:** Provides a convenient way to open the live dashboard.

## System Architecture

```text
HC-SR04 Ultrasonic Sensors
           |
           v
     ESP32 Controllers
       (4 Nodes)
           |
           | Wi-Fi
           v
 Firebase Realtime Database
           |
           v
     Web Dashboard
      (GitHub Pages)
```

## Hardware Requirements

| Component | Quantity |
|---|---:|
| ESP32 Dev Module (38-pin) | 4 |
| HC-SR04 Ultrasonic Sensor | 4 |
| 1 kΩ Resistor | 4 |
| 2 kΩ Resistor | 4 |
| Jumper wires | As required |

## Hardware Connections

Each ESP32 is connected to an HC-SR04 ultrasonic sensor.

| ESP32 Pin | HC-SR04 Pin |
|---|---|
| VIN (5V) | VCC |
| GPIO 5 | TRIG |
| GPIO 18 | ECHO (through voltage divider) |
| GND | GND |

**Important:** The HC-SR04 Echo pin can output 5V, whereas ESP32 GPIO pins operate at 3.3V logic. A voltage divider is used to reduce the Echo signal before connecting it to GPIO 18.

The voltage divider uses:
- 1 kΩ resistor between the sensor Echo output and the GPIO junction.
- 2 kΩ resistor between the GPIO junction and GND.

## Software and Technologies

- ESP32
- Arduino IDE
- Embedded C/C++
- HC-SR04 ultrasonic sensing
- Firebase Realtime Database
- HTML
- CSS
- JavaScript
- GitHub Pages

## How ParkSense Works

1. The HC-SR04 sensor measures the distance between the sensor and an object in the parking slot.
2. The ESP32 processes the sensor readings to determine the parking-slot occupancy state.
3. A confirmation interval is used before changing the occupancy state.
4. The ESP32 sends the readings and status information to Firebase Realtime Database through Wi-Fi.
5. The web dashboard retrieves the latest information from Firebase.
6. Users can view parking availability, distance readings, parking duration, and estimated charges.

### Occupancy Detection Configuration

The current prototype uses the following thresholds:

| Condition | Threshold | Confirmation Time |
|---|---:|---:|
| Occupied | ≤ 100 cm | 30 seconds |
| Available | ≥ 110 cm | 10 seconds |

The separation between the two distance thresholds helps prevent frequent state changes due to small variations in sensor readings.

### Estimated Parking Billing

The dashboard calculates estimated parking charges using a rate of ₹20 per hour.

**Formula:**

```text
Estimated Charge = (Elapsed Time in Seconds × 20) / 3600
```

This is a prototype billing calculation and does not involve online payment processing.

## Live Dashboard

**Dashboard:** https://chandanij.github.io/ParkSense/

The dashboard provides:
- Total parking capacity
- Available and occupied slot counts
- Individual slot occupancy status
- Ultrasonic distance readings
- Device connectivity information
- Parking-session duration
- Estimated parking charges

![ParkSense Dashboard QR Code](qr-code.png)

Scan the QR code to access the live dashboard.

## Repository Structure

```text
ParkSense/
│
├── README.md
├── index.html
├── ParkSense.ino
├── qr-code.png
├── ParkSense_Report.pdf
└── ParkSense_Report_Source.zip
```

| File/Folder | Description |
|---|---|
| `index.html` | Main web dashboard and GitHub Pages entry point |
| `qr-code.png` | QR code for dashboard access |
| `ParkSense.ino` | ESP32 firmware |
| `ParkSense_Report.pdf` | Project Report file |
| `ParkSense_Report_Source.zip` | Project LaTeX source file |

## Setup and Deployment

### 1. Firebase Configuration

1. Create a Firebase project.
2. Enable Firebase Realtime Database.
3. Configure the database URL in the ESP32 firmware and dashboard.
4. Ensure that the database contains the device records expected by the firmware under `/devices/device1` through `/devices/device4`.
5. Configure appropriate database security rules.

### 2. ESP32 Configuration

1. Open `ParkSense.ino` using Arduino IDE.
2. Select the ESP32 Dev Module board.
3. Configure the Wi-Fi credentials and Firebase settings.
4. Connect the ESP32 according to the hardware connections described above.
5. Upload the firmware to the ESP32 board.
6. Repeat the configuration for the other sensor nodes, ensuring that each uses its corresponding device identifier.

### 3. Dashboard Deployment

The dashboard is hosted using GitHub Pages.

1. Push the project files to the GitHub repository.
2. Open the repository's **Settings → Pages**.
3. Select deployment from the main branch and the repository root.
4. Save the configuration.
5. Access the deployed dashboard using the live link above.

## Project Report

The complete project documentation and implementation details are available here:

- [Project Report (PDF)](ParkSense_Report.pdf)
- [LaTeX Source Files](ParkSense_Report_Source.zip)

## Limitations and Future Improvements

The current prototype has some limitations:

- Sensor readings can be affected by sensor positioning and object geometry.
- Confirmation intervals introduce a delay in occupancy-state updates.
- Network interruptions can affect cloud synchronization.
- Parking-session information is currently maintained in device memory and may not persist across device reboots.
- Comprehensive simultaneous testing and long-duration evaluation of all four nodes remain future work.
- Firebase security configuration and secure TLS certificate verification need to be addressed before production deployment.

Potential future improvements include sensor calibration, persistent parking-session management, improved sensor fault detection, and more extensive multi-slot reliability testing.

## Author

**Chandani Kumari Jha**  
Department of Computer Science and Information Systems (CSIS)  
BITS Pilani, K. K. Birla Goa Campus, India
