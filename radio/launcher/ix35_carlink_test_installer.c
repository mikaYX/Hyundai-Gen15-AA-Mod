#include "test_installer.h"

#define CARLINK_PIPE_EXE L"IX35CarlinkPipes.exe"
#define CARLINK_PIPE_DLL L"IX35CarlinkHost.dll"
#define CARLINK_PIPE_DIR L"\\Storage Card\\CarlinkUSB"
#define CARLINK_PIPE_TEMP L"\\Temp\\" CARLINK_PIPE_EXE

static const TestFile carlink_test_files[] = {
    {L"IX35Diag\\CarlinkPipes\\" CARLINK_PIPE_DLL, CARLINK_PIPE_DIR L"\\" CARLINK_PIPE_DLL,
     IX35_CARLINK_DLL_SIZE, IX35_CARLINK_DLL_CRC},
#ifdef IX35_CARLINK_DISPLAY
    {L"IX35Diag\\CarlinkPipes\\IX35Dec3.dll", CARLINK_PIPE_DIR L"\\IX35Dec3.dll",
     IX35_CARLINK_DEC_SIZE, IX35_CARLINK_DEC_CRC},
    {L"IX35Diag\\CarlinkPipes\\IX35CarlinkView.exe", L"\\Temp\\IX35CarlinkView.exe",
     IX35_CARLINK_VIEW_SIZE, IX35_CARLINK_VIEW_CRC},
#ifdef IX35_CARLINK_REFERENCE
    {L"IX35Diag\\CarlinkPipes\\IX35CarlinkReference.exe", L"\\Temp\\IX35CarlinkReference.exe",
     IX35_CARLINK_REF_SIZE, IX35_CARLINK_REF_CRC},
    {L"IX35Diag\\CarlinkPipes\\CarlinkReference.haa", CARLINK_PIPE_DIR L"\\CarlinkReference.haa",
     IX35_CARLINK_HAA_SIZE, IX35_CARLINK_HAA_CRC},
#endif
#endif
    {L"IX35Diag\\" CARLINK_PIPE_EXE, CARLINK_PIPE_TEMP,
     IX35_CARLINK_EXE_SIZE, IX35_CARLINK_EXE_CRC}
};

void WINAPI DiagEntry(void)
{
    BOOL started=test_install_and_launch(CARLINK_PIPE_DIR,carlink_test_files,
                    sizeof(carlink_test_files)/sizeof(carlink_test_files[0]),
                    CARLINK_PIPE_TEMP,L"Test USB Carlinkit");
    ExitProcess(started ? 0 : 1);
}
