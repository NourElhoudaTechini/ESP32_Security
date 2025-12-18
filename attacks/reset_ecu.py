"""
Reset ECU to normal state
"""

import socket
import time

ECU_IP = "192.168.4.1"
ECU_PORT = 9999

def reset_ecu():
    print("\n" + "="*50)
    print("   ECU RESET")
    print("="*50 + "\n")
    
    try:
        sock = socket.socket(socket.AF_INET, socket.SOCK_STREAM)
        sock.settimeout(3)
        sock.connect((ECU_IP, ECU_PORT))
        
        print("[*] Sending RESET command...")
        sock.send(b"RESET\n")
        time.sleep(0.5)
        response = sock.recv(1024).decode().strip()
        print("    Response: {}\n".format(response))
        
        print("[*] Clearing check engine light...")
        sock.send(b"CLEAR_CHECK_ENGINE\n")
        time.sleep(0.5)
        response = sock.recv(1024).decode().strip()
        print("    Response: {}\n".format(response))
        
        print("[*] Verifying ECU state...")
        sock.send(b"GET_DATA\n")
        time.sleep(0.5)
        response = sock.recv(1024).decode().strip()
        print("    ECU Data: {}\n".format(response))
        
        sock.close()
        print("[OK] ECU reset to normal!\n")
        
    except Exception as e:
        print("[X] Error: {}".format(e))
        print("    Make sure you're connected to CAR_ECU_NET WiFi\n")

if __name__ == "__main__":
    reset_ecu()
    input("Press ENTER to exit...")
