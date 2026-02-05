/*
 * cpu_usage_service.c
 *
 * A Windows service that collects total CPU usage using PDH and sends it
 * via a serial port (COM3) to an Arduino.
 *
 * Compile with gcc (MinGW) using:
 *   gcc cpu_usage_service.c -o cpu_usage_service.exe -lpdh -ladvapi32
 */

 #include <windows.h>
 #include <stdio.h>
 #include <stdlib.h>
 #include <pdh.h>
 
 #pragma comment(lib, "pdh.lib")
 
 #define SERVICE_NAME "CpuUsageService"
 #define COM_PORT "\\\\.\\COM3"  // Use extended name syntax for COM ports > COM9 if needed.
 #define BAUD_RATE CBR_9600
 
 // Global service status variables.
 SERVICE_STATUS          g_ServiceStatus = {0};
 SERVICE_STATUS_HANDLE   g_StatusHandle = NULL;
 HANDLE                  g_ServiceStopEvent = NULL;
 HANDLE                  hSerial = INVALID_HANDLE_VALUE;
 
 VOID ReportServiceStatus(DWORD dwCurrentState, DWORD dwWin32ExitCode, DWORD dwWaitHint)
 {
     static DWORD dwCheckPoint = 1;
     
     g_ServiceStatus.dwCurrentState = dwCurrentState;
     g_ServiceStatus.dwWin32ExitCode = dwWin32ExitCode;
     g_ServiceStatus.dwWaitHint = dwWaitHint;
     
     if(dwCurrentState == SERVICE_START_PENDING)
         g_ServiceStatus.dwControlsAccepted = 0;
     else
         g_ServiceStatus.dwControlsAccepted = SERVICE_ACCEPT_STOP;
     
     if((dwCurrentState == SERVICE_RUNNING) || (dwCurrentState == SERVICE_STOPPED))
         g_ServiceStatus.dwCheckPoint = 0;
     else
         g_ServiceStatus.dwCheckPoint = dwCheckPoint++;
     
     // Report the status of the service to the SCM.
     SetServiceStatus(g_StatusHandle, &g_ServiceStatus);
 }
 
 VOID WINAPI ServiceCtrlHandler(DWORD dwCtrl)
 {
     switch(dwCtrl)
     {
         case SERVICE_CONTROL_STOP:
             ReportServiceStatus(SERVICE_STOP_PENDING, NO_ERROR, 0);
             // Signal the service to stop.
             SetEvent(g_ServiceStopEvent);
             break;
         default:
             break;
     }
 }
 
 DWORD WINAPI ServiceWorkerThread(LPVOID lpParam)
 {
     PDH_HQUERY hQuery;
     PDH_HCOUNTER hCounter;
     PDH_STATUS pdhStatus;
     PDH_FMT_COUNTERVALUE counterVal;
     char sendBuffer[64];
     DWORD bytesWritten;
     
     // Open PDH query for total CPU usage.
     pdhStatus = PdhOpenQuery(NULL, 0, &hQuery);
     if(pdhStatus != ERROR_SUCCESS)
     {
         return 1;
     }
     
     pdhStatus = PdhAddEnglishCounter(hQuery, "\\Processor(_Total)\\% Processor Time", 0, &hCounter);
     if(pdhStatus != ERROR_SUCCESS)
     {
         PdhCloseQuery(hQuery);
         return 1;
     }
     
     // Initialize serial port.
     hSerial = CreateFileA(COM_PORT,
                           GENERIC_WRITE,
                           0,
                           NULL,
                           OPEN_EXISTING,
                           0,
                           NULL);
     if (hSerial == INVALID_HANDLE_VALUE)
     {
         PdhCloseQuery(hQuery);
         return 1;
     }
     
     DCB dcbSerialParams = {0};
     dcbSerialParams.DCBlength = sizeof(DCB);
     if (!GetCommState(hSerial, &dcbSerialParams))
     {
         CloseHandle(hSerial);
         PdhCloseQuery(hQuery);
         return 1;
     }
     dcbSerialParams.BaudRate = BAUD_RATE;
     dcbSerialParams.ByteSize = 8;
     dcbSerialParams.StopBits = ONESTOPBIT;
     dcbSerialParams.Parity   = NOPARITY;
     
     if (!SetCommState(hSerial, &dcbSerialParams))
     {
         CloseHandle(hSerial);
         PdhCloseQuery(hQuery);
         return 1;
     }
     
     // Optionally set timeouts.
     COMMTIMEOUTS timeouts = {0};
     timeouts.ReadIntervalTimeout = 50;
     timeouts.ReadTotalTimeoutConstant = 50;
     timeouts.ReadTotalTimeoutMultiplier = 10;
     timeouts.WriteTotalTimeoutConstant = 50;
     timeouts.WriteTotalTimeoutMultiplier = 10;
     SetCommTimeouts(hSerial, &timeouts);
     
     // Main service loop.
     while(WaitForSingleObject(g_ServiceStopEvent, 0) != WAIT_OBJECT_0)
     {
         // Collect new sample.
         pdhStatus = PdhCollectQueryData(hQuery);
         if(pdhStatus == ERROR_SUCCESS)
         {
             pdhStatus = PdhGetFormattedCounterValue(hCounter, PDH_FMT_DOUBLE, NULL, &counterVal);
             if(pdhStatus == ERROR_SUCCESS)
             {
                 // Format the CPU usage value as a string.
                 sprintf(sendBuffer, "CPU: %.2f%%\n", counterVal.doubleValue);
                 // Write to the serial port.
                 if (!WriteFile(hSerial, sendBuffer, (DWORD)strlen(sendBuffer), &bytesWritten, NULL))
                 {
                     // Optionally, handle write errors.
                 }
             }
         }
         Sleep(1000); // Wait for 1 second.
     }
     
     // Cleanup.
     CloseHandle(hSerial);
     PdhCloseQuery(hQuery);
     
     return ERROR_SUCCESS;
 }
 
 VOID WINAPI ServiceMain(DWORD argc, LPTSTR *argv)
 {
     DWORD Status = E_FAIL;
     
     // Register our service control handler.
     g_StatusHandle = RegisterServiceCtrlHandler(SERVICE_NAME, ServiceCtrlHandler);
     if (g_StatusHandle == NULL)
     {
         return;
     }
     
     // Initialize service status structure.
     ZeroMemory(&g_ServiceStatus, sizeof(g_ServiceStatus));
     g_ServiceStatus.dwServiceType = SERVICE_WIN32_OWN_PROCESS;
     
     ReportServiceStatus(SERVICE_START_PENDING, NO_ERROR, 3000);
     
     // Create an event to signal when service should stop.
     g_ServiceStopEvent = CreateEvent(NULL, TRUE, FALSE, NULL);
     if (g_ServiceStopEvent == NULL)
     {
         ReportServiceStatus(SERVICE_STOPPED, GetLastError(), 0);
         return;
     }
     
     // Report running status.
     ReportServiceStatus(SERVICE_RUNNING, NO_ERROR, 0);
     
     // Start worker thread.
     HANDLE hThread = CreateThread(NULL, 0, ServiceWorkerThread, NULL, 0, NULL);
     if (hThread == NULL)
     {
         ReportServiceStatus(SERVICE_STOPPED, GetLastError(), 0);
         CloseHandle(g_ServiceStopEvent);
         return;
     }
     
     // Wait until our worker thread exits.
     WaitForSingleObject(hThread, INFINITE);
     CloseHandle(hThread);
     CloseHandle(g_ServiceStopEvent);
     
     ReportServiceStatus(SERVICE_STOPPED, NO_ERROR, 0);
 }
 
 int main(int argc, char* argv[])
 {
     SERVICE_TABLE_ENTRY ServiceTable[] =
     {
         { SERVICE_NAME, ServiceMain },
         { NULL, NULL }
     };
 
     // This call returns when the service has stopped.
     if (StartServiceCtrlDispatcher(ServiceTable) == FALSE)
     {
         return GetLastError();
     }
 
     return 0;
 }
 