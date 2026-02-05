using System;
using System.IO.Ports;
using System.Diagnostics;
using System.Threading;
using LibreHardwareMonitor.Hardware;  // Use LibreHardwareMonitor instead of OpenHardwareMonitor

class Program
{
    static SerialPort serialPort;
    static Computer computer = new Computer() { IsCpuEnabled = true, IsMemoryEnabled = true };

    static void Main()
    {
        // Initialize LibreHardwareMonitor
        computer.Open();

        // Initialize Serial Communication
        serialPort = new SerialPort("COM3", 115200); // Change to your Arduino's port
        serialPort.Open();

        while (true)
        {
            int cpuUsage = Convert.ToInt32(GetCpuUsage(computer));
            // float ramUsage = GetRAMUsage();
            int temp = Convert.ToInt32(GetCPUTemperature());
            string data = $"{cpuUsage},{temp}\n";
            //data = $"1,1\n";
            serialPort.WriteLine(data);

            Console.WriteLine($"Sent: {data}");
            Thread.Sleep(500);  // Adjust update frequency
        }
    }

    static float GetCpuUsage(Computer computer)
    {
        foreach (var hardware in computer.Hardware)
        {
            if (hardware.HardwareType == HardwareType.Cpu)
            {
                hardware.Update();
                foreach (var sensor in hardware.Sensors)
                {
                    if (sensor.SensorType == SensorType.Load && sensor.Name == "CPU Total")
                    {
                        return sensor.Value.GetValueOrDefault(0);
                    }
                }
            }
        }
        return 0; // Default value
    }

    static float GetRAMUsage()
    {
        using (var searcher = new System.Management.ManagementObjectSearcher("SELECT * FROM Win32_OperatingSystem"))
        {
            foreach (System.Management.ManagementObject obj in searcher.Get())
            {
                ulong totalMemory = (ulong)obj["TotalVisibleMemorySize"];
                ulong freeMemory = (ulong)obj["FreePhysicalMemory"];
                return 100 - ((float)freeMemory / totalMemory * 100);
            }
        }
        return 0;
    }

    static float GetCPUTemperature()
    {
        foreach (IHardware hardware in computer.Hardware)
        {
            if (hardware.HardwareType == HardwareType.Cpu)
            {
                hardware.Update();
                foreach (ISensor sensor in hardware.Sensors)
                {
                    if (sensor.SensorType == SensorType.Temperature)
                    {
                        return sensor.Value ?? 0; // Return first temperature found
                    }
                }
            }
        }
        return 0; // Default value if no sensor found
    }
}
