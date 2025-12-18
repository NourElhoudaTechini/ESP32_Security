# 🚗 ESP32 ECU Security Simulator

## Sécurité Embarquée - INSAT Project

---

## 📋 Project Overview

This project demonstrates **3 types of security attacks** on a simulated car ECU (Electronic Control Unit):

1. **Data Injection Attack** - Falsify sensor readings
2. **DoS Flood Attack** - Overwhelm the system with requests
3. **Buffer Overflow Attack** - Send malformed/oversized data

---

## 🔧 Hardware Required

- **ESP32 Development Board** (only!)
- USB Cable for connection

---

## 📺 How to Record Your Video

### **Step 1: Setup (show once at the beginning)**

1. Upload the code to ESP32
2. Open Serial Monitor briefly to show it's running
3. Connect your laptop WiFi to: `CAR_ECU_NET` (password: `securite123`)

### **Step 2: Open Two Windows Side by Side**

**Window 1 (LEFT):** Web Browser

- URL: `http://192.168.4.1`
- Shows the ECU monitoring dashboard

**Window 2 (RIGHT):** Command Prompt/PowerShell

- For running attack scripts

---

## 🎬 Recording Each Attack

### **Attack 1: Data Injection**

```powershell
cd c:\Users\NidhalChelhi\Desktop\ESP32_Security_Project\attacks
python attack1_injection.py
```

- **What to say:** "This attack injects false data into the ECU's sensors"
- **What to show:** Dashboard values changing, red warnings appearing

### **Attack 2: DoS Flood**

First, reset the ECU:

```powershell
python reset_ecu.py
```

Then run the attack:

```powershell
python attack2_dos.py
```

- **What to say:** "This attack floods the ECU with thousands of commands"
- **What to show:** Dashboard showing multiple anomalies, system logs filling up

### **Attack 3: Buffer Overflow**

First, reset the ECU:

```powershell
python reset_ecu.py
```

Then run the attack:

```powershell
python attack3_overflow.py
```

- **What to say:** "This attack sends oversized data to potentially crash the system"
- **What to show:** Dashboard errors, engine stopping

---

## 📁 Project Structure

```
ESP32_Security_Project/
├── src/
│   └── main.cpp          ← ESP32 ECU code
├── attacks/
│   ├── attack1_injection.py   ← Data injection
│   ├── attack2_dos.py         ← DoS flood
│   ├── attack3_overflow.py    ← Buffer overflow
│   └── reset_ecu.py           ← Reset utility
├── platformio.ini
└── README.md
```

---

## 🌐 Network Details

- **WiFi SSID:** CAR_ECU_NET
- **Password:** securite123
- **Dashboard:** http://192.168.4.1
- **Attack Port:** 9999 (TCP)

---

## ⚠️ Educational Purpose Only

This project is for the Sécurité Embarquée course.
All attacks are simulated on isolated hardware.
