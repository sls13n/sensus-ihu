# ProcessRunner

ProcessRunner is a simple Windows CE console application that reads a configuration file containing commands and their arguments, then executes each command as a separate process. It is designed to automate the launching of multiple executables with specified arguments, typically from a USB on Sensus IHU

## Features
- Reads up to 20 lines from a configuration file (default: `run.txt` on a specified path).
- Each line in the config file should be a comma-separated list: `<executable_path>,<arguments>`
- Launches each executable with its arguments.

## Usage

1. **Prepare the Config File**
   - Create a text file named `run.txt` on your desired path (e.g., `\UH10\run.txt`).
   - Each line should be formatted as:
     ```
     \Path\To\Executable.exe,argument1 argument2
     ```
   - Example:
     ```
     \UH10\CopyFile.exe,\UH10\console.dll \Windows\console.dll
     \UH10\CopyFile.exe,\UH10\cmd.exe \Windows\cmd.exe
     \Windows\cmd.exe,/C \UH10\1_reg_export_all.cmd > \UH10\reg_export_log.txt
     ```

3. **Run the Application**
   - Rename compiled `ProcessRunner.exe` to one of Sensus App executables names and overide native app executable in HDD.
   - Ensure the config file exists at the path specified in the code (default: `\UH10\run.txt`).
   - Run the application from Sensus that was overided. It will read each line, parse the executable and arguments, print them, and attempt to launch each process.

## Requirements
- Windows Embedded Compact 7

## License
This project is provided as-is for educational and automation purposes. No warranty is provided.
