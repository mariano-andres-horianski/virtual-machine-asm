; MV1 example: sum integers 1..5 into EAX, store at [DS+0], print in decimal via SYS 0x2, and halt.
; Expected output: [002E]: 15

        MOV EAX, 0          ; accumulator = 0
        MOV EBX, 5          ; counter = 5
loop:   ADD EAX, EBX        ; accumulator += counter
        SUB EBX, 1          ; counter--
        CMP EBX, 0          ; counter == 0?
        JNZ loop            ; repeat while counter != 0
        MOV [DS+0], EAX     ; store result (15) at DS+0 (4 bytes, big-endian)
        MOV EDX, DS         ; pointer to DS+0
        LDH ECX, 4          ; cell size = 4 bytes
        LDL ECX, 1          ; cell count = 1
        MOV EAX, 1          ; SYS 0x2 mode: decimal (0x01)
        SYS 2               ; write memory cell to stdout
        STOP                ; halt VM
