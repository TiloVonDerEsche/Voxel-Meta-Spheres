#ifdef _WIN32
#include <windows.h>
#else
#include <pthread.h>
#include <unistd.h> //read(), close()
#endif

#ifdef _WIN32
HANDLE hPipeReaderThread = NULL;
DWORD pipeReaderThreadId = 0;
#else
pthread_t pipeReaderThread;
#endif

//Reads uint32 values from stdin, and saves them to current_TID atomic.
#ifdef _WIN32
DWORD WINAPI pipe_reader_thread(LPVOID lpParam) {
#else
void* pipe_reader_thread(void* arg) {
#endif
    printf("[3D_Vis] Starting pipe_reader_thread...\n");

    uint32_t received_value;

    // Read raw bytes from stdin file descriptor
    while (1) {
        ssize_t bytes_read;
#ifdef _WIN32
        DWORD total_read = 0;
        // Using ReadFile for Windows handles/stdin descriptor
	HANDLE hStdin = GetStdHandle(STD_INPUT_HANDLE);
	fprintf(stdout, "[3D_Vis] Calling ReadFile on stdin handle: %p\n", hStdin); fflush(stdout);
        BOOL success = ReadFile(hStdin, &received_value, sizeof(uint32_t), &total_read, NULL);
        if (!success || total_read == 0) {
	   fprintf(stderr, "[3D_Vis] ReadFile failed or EOF reached.\n"
		" GetLastError: %lu\n", GetLastError());
           fflush(stderr);
           break;}
        //NOTE might cause unintended exiting
#else
        bytes_read = read(0, &received_value, sizeof(uint32_t));
        if (bytes_read <= 0) { break; }
        //NOTE might cause unintended exiting
#endif
        //sentinel value, used as signal for replot,
        //due to external track_list.csv modification
        if (received_value == UINT32_MAX) {
            replot_requested.store(true, std::memory_order_release);
            printf("[3D_Vis] Background thread received replot sentinel.\n");
            continue; //skip T_ID logic
        } else if (received_value < numTracks) {
            current_TID = received_value;
        } else {
            current_TID = numTracks - 1;
            fprintf(stderr, "[3D_Vis] Warning: Received out of bounds T_ID: %u, clamped to %u!\n",
              received_value, current_TID.load());
        }
        printf("[3D_Vis] Background thread received T_ID: %u\n", current_TID.load());
    }

    return 0;
}


void start_pipe_listener_thread() {
#ifdef _WIN32
    hPipeReaderThread = CreateThread(NULL, 0, pipe_reader_thread, NULL, 0, &pipeReaderThreadId);
    if (hPipeReaderThread == NULL) {
        fprintf(stderr, "Error: Failed to create Windows pipe reader thread.\n");
    }
#else
    int rc = pthread_create(&pipeReaderThread, NULL, pipe_reader_thread, NULL);
    if (rc != 0) {
        fprintf(stderr, "Error: Failed to create POSIX pthread.\n");
    }
#endif
}



//Close pipeReaderThread, when exiting the 3D_Vis Application
void close_window_callback(void) {
    static int is_closing = 0;
    if (is_closing) return; // Prevent re-entry
    is_closing = 1;

    //cleanup_plot_resources();
    printf("[3D_Vis] Window closed. Shutting down background pipe reader...\n");

    //Force close the underlying input file descriptor/handle
#ifdef _WIN32
    //TODO test on windows!
    HANDLE hStdin = GetStdHandle(STD_INPUT_HANDLE);
    if (hStdin != INVALID_HANDLE_VALUE) {
        CancelSynchronousIo(hPipeReaderThread);
        CloseHandle(hStdin);
    }
#else
    // Cancel the background thread blocked on read(0, ...)
    pthread_cancel(pipeReaderThread);
    close(0);
#endif

    //Join the background thread
#ifdef _WIN32
    if (hPipeReaderThread != NULL) {
        DWORD waitResult = WaitForSingleObject(hPipeReaderThread, 1000);
        if (waitResult == WAIT_TIMEOUT) {
            fprintf(stderr, "[3D_Vis] Warning: Pipe reader thread did not exit in time, terminating...\n");
            TerminateThread(hPipeReaderThread, 1);
        }
        CloseHandle(hPipeReaderThread);
        hPipeReaderThread = NULL;
    }
#else
    void* res;
    int rc = pthread_join(pipeReaderThread, &res);
    if (rc != 0 && rc != ESRCH) {
        fprintf(stderr, "[3D_Vis] Error: Failed to join POSIX pthread (code: %d).\n", rc);
    }
#endif

    printf("[3D_Vis] Exiting 3D_Visualizer...\n");
    exit(0);
}
