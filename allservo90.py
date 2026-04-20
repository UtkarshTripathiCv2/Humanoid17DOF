nano center_servos.py

import time
from adafruit_servokit import ServoKit

# Initialize the PCA9685 for 16 channels
kit = ServoKit(channels=16)

print("Centering all 16 servos to 90 degrees...")

# Loop through every channel from 0 to 15
for i in range(16):
    print(f"Centering Servo {i}")
    kit.servo[i].angle = 90
    # Small sleep to prevent a massive current spike from 
    # all motors jumping at the exact same microsecond
    time.sleep(0.05)

print("Done. All servos are now at 90 degrees.")
