#!/usr/bin/python3
import os
import time

print(f"Hello from Python! I am process {os.getpid()}, started by process {os.getppid()}.")
for i in range(3, 0, -1):
    print(i, "...")
    time.sleep(1)
print("Goodbye!")
