#!/usr/bin/python3
# The same hello as hello.c, written in Python.
import os

print("Hello World from Mehmet Linux!")
print("This is Python.")
print(f"I am process {os.getpid()}, started by process {os.getppid()}.")
