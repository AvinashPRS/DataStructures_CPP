#include <errno.h>
#include <stdint.h>
#include <stdio.h>
#include <stdlib.h>

/* Define ssize_t if compiling on a non-POSIX platform (e.g., Windows MSVC) */
#if defined(_MSC_VER)
#include <BaseTsd.h>
typedef SSIZE_T ssize_t;
#else
#include <sys/types.h>
#endif


/*
• Buffer Ownership & Reuse. The caller passes the address of a char * initialized to NULL and a 
size_t initialized to 0. Passing the same line and len into subsequent calls reuses the already 
allocated heap block without calling malloc again.

• Includes the Newline. Unlike C++'s std::getline, C's POSIX getline keeps the trailing '\n' character
 inside the buffer before the '\0' terminator.

 • Memory Safety on realloc Failure. Storing the return value of realloc in a temporary pointer (new_buf)
prevents a memory leak if resizing fails, leaving *lineptr valid so the caller can still free() it.

• Return Value. Returns the number of characters read (excluding '\0'), or -1 on EOF or error.
If you'd like to extend this further, I can show how to generalize it into getdelim() (to support arbitrary delimiters like '\0' or ',') or how to optimize throughput using flockfile and getc_unlocked on POSIX systems. Would either of those help?

Why do we need double pointer for lineptr? Because we want to modify the caller's pointer to point
to the newly allocated buffer. If we used a single pointer, we would only modify a local copy of the
pointer,
and the caller would not see the change. By using a double pointer (char **lineptr), we can dereference
it and change the original pointer in the caller's scope.


*/


// custom implementation of getline() for C17 standard:
ssize_t my_getline(char **lineptr, size_t *n, FILE *stream) {         // Note how the FILE *stream parameter allows reading from any file stream, not just stdin
    /* 1. Validate arguments per POSIX specification */
    if (lineptr == NULL || n == NULL || stream == NULL) {
        errno = EINVAL;
        return -1;
    }

    /* 2. Allocate an initial buffer if caller passed NULL or size 0 */
    if (*lineptr == NULL || *n == 0) {
        size_t init_size = 128;
        char *buf = (char *)malloc(init_size*sizeof(char));      // char *buf = (char *)malloc(init_size);
        if (buf == NULL) {
            return -1; /* malloc sets errno = ENOMEM */
        }
        *lineptr = buf;
        *n = init_size;
    }

    size_t pos = 0;
    int ch;

    /* 3. Read characters until '\n' or EOF */
    while ((ch = fgetc(stream)) != EOF) {
        /* Ensure space for the new character plus the trailing '\0' */
        if (pos + 2 > *n) {
            /* Guard against size_t overflow */
            if (*n > SIZE_MAX / 2) {
                errno = EOVERFLOW;
                return -1;
            }

            size_t new_size = *n * 2;
            char *new_buf = (char *)realloc(*lineptr, new_size);
            if (new_buf == NULL) {
                return -1; /* realloc sets errno = ENOMEM; original buffer stays intact */
            }
            *lineptr = new_buf;
            *n = new_size;
        }

        (*lineptr)[pos++] = (char)ch;

        if (ch == '\n') {
            break;
        }
    }

    /* 4. Handle EOF with no characters read, or stream read error */
    if (pos == 0 || ferror(stream)) {
        return -1;
    }

    /* 5. Null-terminate the string and return character count */
    (*lineptr)[pos] = '\0';
    return (ssize_t)pos;
}

/* --- Example Usage --- */
int main(int argc, char **argv) {
    char *line = NULL;
    size_t len = 0;
    ssize_t nread;

    printf("Enter lines of text (Ctrl+D on Unix or Ctrl+Z on Windows to stop):\n");

    /* Reuse the same buffer across calls to avoid repeated allocations */
    while ((nread = my_getline(&line, &len, stdin)) != -1) {
        printf("Read %zd chars (buffer capacity %zu): %s", nread, len, line);
    }

    /* Caller is always responsible for freeing the allocated buffer */
    free(line);

    // take the input from the file and print it to the console
     
    /* Allow passing a filename via command line, or default to "sample.txt" */
    const char *filename = (argc > 1) ? argv[1] : "sample.txt";

    FILE *fp = fopen(filename, "r");
    if (fp == NULL) {
        perror("Error opening file");
        return EXIT_FAILURE;
    }

    // ==================Now read the file line by line using my_getline()=========================
    char *line1 = NULL;
    size_t len1 = 0;
    ssize_t nread1;
    size_t line_num = 1;

    while ((nread1 = my_getline(&line1, &len1, fp)) != -1) {                   // note the input is fp, not stdin
        printf("Line %zu (%zd chars): %s", line_num++, nread1, line1);
    }

    /* Check if the loop stopped because of an I/O error rather than normal EOF */
    if (ferror(fp)) {
        perror("Error reading file");
    }

    /* Clean up heap memory and close the file handle */
    free(line1);
    fclose(fp);

    return EXIT_SUCCESS;
}


/*


Side-by-Side Stack State


Execution Step	main's line (0x1000)	broken_alloc's ptr (0x2000)	Heap (0x9000)
1. char *line = NULL;	0x0 (NULL)	(does not exist)	(unallocated)
2. Enter broken_alloc(line)	0x0 (NULL)	0x0 (copied value)	(unallocated)
3. ptr = malloc(128);	0x0 (NULL)	0x9000 (updated)	[128 bytes]
4. Exit broken_alloc	0x0 (NULL)	(destroyed)	[128 bytes] (Leaked!)


// BROKEN: Single pointer cannot update the caller's pointer variable
void broken_alloc(char *ptr) {
    ptr = malloc(128); // Only modifies the local copy of 'ptr'!
}

int main(void) {
    char *line = NULL;
    broken_alloc(line);
    // 'line' is STILL NULL here! Memory is leaked and dereferencing crashes.
    return 0;
}


//You can use a single pointer (char *buf) if you give up dynamic resizing
//and make the caller pre-allocate a fixed-size buffer—which is exactly how standard fgets() works:

// Single-pointer alternative (fixed capacity, truncates long lines)
char buffer[256];
while (fgets(buffer, sizeof(buffer), fp) != NULL) {
    printf("%s", buffer);
}

// or by resturning a pointer  
#include <stdio.h>
#include <stdlib.h>

// WORKING: Returns the newly allocated heap address to the caller
char *working_alloc(void) {
    char *ptr = malloc(128);
    return ptr; // Passes the 0x9000 heap address back to main
}

int main(void) {
    char *line = working_alloc(); // 'line' now receives 0x9000!
    if (line != NULL) {
        free(line);
    }
    return 0;
}


*/



/*
// working version of code that uses a single pointer, but it requires the caller to pre-allocate a fixed-size buffer. This is similar to how fgets() works in C.


#include <errno.h>
#include <stdio.h>
#include <stdlib.h>

char *my_getline_single(char *line, size_t *n, size_t *out_len, FILE *stream) {
    if (n == NULL || out_len == NULL || stream == NULL) {
        errno = EINVAL;
        return NULL;
    }

    if (line == NULL || *n == 0) {
        *n = 128;
        line = malloc(*n);
        if (line == NULL) {
            return NULL;
        }
    }

    size_t pos = 0;
    int ch;

    while ((ch = fgetc(stream)) != EOF) {
        if (pos + 2 > *n) {
            size_t new_size = *n * 2;
            char *new_buf = realloc(line, new_size);
            if (new_buf == NULL) {
                free(line); // Must free here because caller loses old pointer on NULL return
                return NULL;
            }
            line = new_buf;
            *n = new_size;
        }

        line[pos++] = (char)ch;
        if (ch == '\n') {
            break;
        }
    }

    if (pos == 0 || ferror(stream)) {
        free(line); // Clean up before returning NULL on EOF
        return NULL;
    }

    line[pos] = '\0';
    *out_len = pos;
    return line; // Return the valid (or resized) buffer pointer
}

int main(void) {
    char *line = NULL;
    size_t capacity = 0;
    size_t length = 0;

    //Reassign 'line' on every iteration so realloc updates are captured 
    while ((line = my_getline_single(line, &capacity, &length, stdin)) != NULL) {
        printf("Read %zu chars: %s", length, line);
    }

    //'line' is already NULL when loop ends at EOF, so free(NULL) is a safe no-op 
    free(line);
    return 0;
}


*/