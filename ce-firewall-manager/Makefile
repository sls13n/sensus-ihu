!IFNDEF WINCE700
WINCE700=C:\WINCE700
!ENDIF

!IFNDEF VC9
VC9=C:\Program Files (x86)\Microsoft Visual Studio 9.0
!ENDIF

TARGET=CeFirewallManager.exe
OBJDIR=build
SRCDIR=src
OBJ=$(OBJDIR)\main.obj

CE_TOOLS=$(WINCE700)\sdk\bin\i386\arm
CE_INC=$(WINCE700)\public\COMMON\sdk\inc
CE_OAK_LIB=$(WINCE700)\public\COMMON\oak\lib\armv7\retail
CE_EXP_LIB=$(WINCE700)\public\COMMON\exp\lib\armv7\retail
CE_SDK_LIB=$(WINCE700)\public\COMMON\sdk\lib\armv7\retail
VC_CE_INC=$(VC9)\VC\ce7\include
VC_CE_LIB=$(VC9)\VC\ce7\lib\armv4i

CC="$(CE_TOOLS)\cl.exe"
LINK="$(CE_TOOLS)\link.exe"

CFLAGS=/nologo /W3 /O1 /GS- /D_WIN32_WCE=0x0700 /DUNDER_CE=0x0700 /DWINCE /D_ARM_ /DARM /DARMV7 /DUNICODE /D_UNICODE /I"$(CE_INC)" /I"$(VC_CE_INC)"
LFLAGS=/nologo /MACHINE:THUMB /SUBSYSTEM:WINDOWSCE,7.00 /ENTRY:WinMainCRTStartup /LIBPATH:"$(CE_EXP_LIB)" /LIBPATH:"$(CE_OAK_LIB)" /LIBPATH:"$(CE_SDK_LIB)" /LIBPATH:"$(VC_CE_LIB)"
LIBS=coredll.lib fwpuclnt.lib

all: $(TARGET)

$(OBJDIR):
	@if not exist "$(OBJDIR)" mkdir "$(OBJDIR)"

$(OBJ): $(SRCDIR)\main.c $(OBJDIR)
	$(CC) $(CFLAGS) /c $(SRCDIR)\main.c /Fo$(OBJ)

$(TARGET): $(OBJ)
	$(LINK) $(LFLAGS) /OUT:$(TARGET) $(OBJ) $(LIBS)

clean:
	@if exist "$(OBJDIR)" rmdir /s /q "$(OBJDIR)"
	@if exist "$(TARGET)" del /q "$(TARGET)"
	@if exist "$(TARGET:.exe=.map)" del /q "$(TARGET:.exe=.map)"
