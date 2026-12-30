; v255: where the program is loaded and where its data ends (src/rt_process161.inc: the rest of its last memory page)
        AREA    |C$$code|, CODE, READONLY
        IMPORT  |Image$$RO$$Base|
        IMPORT  |Image$$ZI$$Limit|
        EXPORT  rt255_lim
rt255_lim
        DCD     |Image$$RO$$Base|
        DCD     |Image$$ZI$$Limit|
        END
