import os

print("Content-Type: text/plain")
print()
print(f"PATH_INFO={os.environ.get('PATH_INFO', '')}")
print(f"SCRIPT_NAME={os.environ.get('SCRIPT_NAME', '')}")