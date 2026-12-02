#include <stdio.h>

void abrirbinario(char* ruta)
{
    FILE* f = fopen(ruta, "rb");
    if (f == NULL)
    {
        printf("error: el fichero no existe\n");
        return;
    }
    else
    {

        unsigned char buffer[4096];
        size_t bytes_leidos;

        while ((bytes_leidos = fread(buffer, 1, sizeof buffer, f)) > 0)
        {
            for (int i = 0; i < bytes_leidos; i++)
            {
                switch (buffer[i])
                {
                /* --- PUSH --- */
                case 0x50:
                    printf("PUSH EAX\n");
                    break;
                case 0x51:
                    printf("PUSH ECX\n");
                    break;
                case 0x52:
                    printf("PUSH EDX\n");
                    break;
                case 0x53:
                    printf("PUSH EBX\n");
                    break;
                case 0x54:
                    printf("PUSH ESP\n");
                    break;
                case 0x55:
                    printf("PUSH EBP\n");
                    break;
                case 0x56:
                    printf("PUSH ESI\n");
                    break;
                case 0x57:
                    printf("PUSH EDI\n");
                    break;
                case 0x60:
                    printf("PUSHAD\n");
                    break;
                case 0x68:
                    printf("PUSH imm32\n");
                    break; /* TODO: leer operandos */
                case 0x6A:
                    printf("PUSH imm8\n");
                    break; /* TODO: leer operandos */

                /* --- POP --- */
                case 0x58:
                    printf("POP EAX\n");
                    break;
                case 0x59:
                    printf("POP ECX\n");
                    break;
                case 0x5A:
                    printf("POP EDX\n");
                    break;
                case 0x5B:
                    printf("POP EBX\n");
                    break;
                case 0x5C:
                    printf("POP ESP\n");
                    break;
                case 0x5D:
                    printf("POP EBP\n");
                    break;
                case 0x5E:
                    printf("POP ESI\n");
                    break;
                case 0x5F:
                    printf("POP EDI\n");
                    break;
                case 0x61:
                    printf("POPAD\n");
                    break;

                /* --- INC --- */
                case 0x40:
                    printf("INC EAX\n");
                    break;
                case 0x41:
                    printf("INC ECX\n");
                    break;
                case 0x42:
                    printf("INC EDX\n");
                    break;
                case 0x43:
                    printf("INC EBX\n");
                    break;
                case 0x44:
                    printf("INC ESP\n");
                    break;
                case 0x45:
                    printf("INC EBP\n");
                    break;
                case 0x46:
                    printf("INC ESI\n");
                    break;
                case 0x47:
                    printf("INC EDI\n");
                    break;

                /* --- DEC --- */
                case 0x48:
                    printf("DEC EAX\n");
                    break;
                case 0x49:
                    printf("DEC ECX\n");
                    break;
                case 0x4A:
                    printf("DEC EDX\n");
                    break;
                case 0x4B:
                    printf("DEC EBX\n");
                    break;
                case 0x4C:
                    printf("DEC ESP\n");
                    break;
                case 0x4D:
                    printf("DEC EBP\n");
                    break;
                case 0x4E:
                    printf("DEC ESI\n");
                    break;
                case 0x4F:
                    printf("DEC EDI\n");
                    break;

                /* --- MOV (inmediatos) --- */
                case 0xB0:
                    printf("MOV AL, imm8\n");
                    break; /* TODO: leer operandos */
                case 0xB1:
                    printf("MOV CL, imm8\n");
                    break; /* TODO: leer operandos */
                case 0xB2:
                    printf("MOV DL, imm8\n");
                    break; /* TODO: leer operandos */
                case 0xB3:
                    printf("MOV BL, imm8\n");
                    break; /* TODO: leer operandos */
                case 0xB4:
                    printf("MOV AH, imm8\n");
                    break; /* TODO: leer operandos */
                case 0xB5:
                    printf("MOV CH, imm8\n");
                    break; /* TODO: leer operandos */
                case 0xB6:
                    printf("MOV DH, imm8\n");
                    break; /* TODO: leer operandos */
                case 0xB7:
                    printf("MOV BH, imm8\n");
                    break; /* TODO: leer operandos */
                case 0xB8:
                    printf("MOV EAX, imm32\n");
                    break; /* TODO: leer operandos */
                case 0xB9:
                    printf("MOV ECX, imm32\n");
                    break; /* TODO: leer operandos */
                case 0xBA:
                    printf("MOV EDX, imm32\n");
                    break; /* TODO: leer operandos */
                case 0xBB:
                    printf("MOV EBX, imm32\n");
                    break; /* TODO: leer operandos */
                case 0xBC:
                    printf("MOV ESP, imm32\n");
                    break; /* TODO: leer operandos */
                case 0xBD:
                    printf("MOV EBP, imm32\n");
                    break; /* TODO: leer operandos */
                case 0xBE:
                    printf("MOV ESI, imm32\n");
                    break; /* TODO: leer operandos */
                case 0xBF:
                    printf("MOV EDI, imm32\n");
                    break; /* TODO: leer operandos */

                /* --- XCHG --- */
                case 0x91:
                    printf("XCHG EAX, ECX\n");
                    break;
                case 0x92:
                    printf("XCHG EAX, EDX\n");
                    break;
                case 0x93:
                    printf("XCHG EAX, EBX\n");
                    break;
                case 0x94:
                    printf("XCHG EAX, ESP\n");
                    break;
                case 0x95:
                    printf("XCHG EAX, EBP\n");
                    break;
                case 0x96:
                    printf("XCHG EAX, ESI\n");
                    break;
                case 0x97:
                    printf("XCHG EAX, EDI\n");
                    break;

                /* --- ARITMETICA / LOGICA (acumulador) --- */
                case 0x04:
                    printf("ADD AL, imm8\n");
                    break; /* TODO: leer operandos */
                case 0x05:
                    printf("ADD EAX, imm32\n");
                    break; /* TODO: leer operandos */
                case 0x0C:
                    printf("OR AL, imm8\n");
                    break; /* TODO: leer operandos */
                case 0x0D:
                    printf("OR EAX, imm32\n");
                    break; /* TODO: leer operandos */
                case 0x24:
                    printf("AND AL, imm8\n");
                    break; /* TODO: leer operandos */
                case 0x25:
                    printf("AND EAX, imm32\n");
                    break; /* TODO: leer operandos */
                case 0x2C:
                    printf("SUB AL, imm8\n");
                    break; /* TODO: leer operandos */
                case 0x2D:
                    printf("SUB EAX, imm32\n");
                    break; /* TODO: leer operandos */
                case 0x34:
                    printf("XOR AL, imm8\n");
                    break; /* TODO: leer operandos */
                case 0x35:
                    printf("XOR EAX, imm32\n");
                    break; /* TODO: leer operandos */
                case 0x3C:
                    printf("CMP AL, imm8\n");
                    break; /* TODO: leer operandos */
                case 0x3D:
                    printf("CMP EAX, imm32\n");
                    break; /* TODO: leer operandos */
                case 0xA8:
                    printf("TEST AL, imm8\n");
                    break; /* TODO: leer operandos */
                case 0xA9:
                    printf("TEST EAX, imm32\n");
                    break; /* TODO: leer operandos */

                /* --- CALL / JMP / LOOP --- */
                case 0xE0:
                    printf("LOOPNE rel8\n");
                    break; /* TODO: leer operandos */
                case 0xE1:
                    printf("LOOPE rel8\n");
                    break; /* TODO: leer operandos */
                case 0xE2:
                    printf("LOOP rel8\n");
                    break; /* TODO: leer operandos */
                case 0xE3:
                    printf("JECXZ rel8\n");
                    break; /* TODO: leer operandos */
                case 0xE8:
                    printf("CALL rel32\n");
                    break; /* TODO: leer operandos */
                case 0xE9:
                    printf("JMP rel32\n");
                    break; /* TODO: leer operandos */
                case 0xEB:
                    printf("JMP rel8\n");
                    break; /* TODO: leer operandos */

                /* --- Jcc (saltos condicionales) --- */
                case 0x70:
                    printf("JO rel8\n");
                    break; /* TODO: leer operandos */
                case 0x71:
                    printf("JNO rel8\n");
                    break; /* TODO: leer operandos */
                case 0x72:
                    printf("JB rel8\n");
                    break; /* TODO: leer operandos */
                case 0x73:
                    printf("JAE rel8\n");
                    break; /* TODO: leer operandos */
                case 0x74:
                    printf("JE rel8\n");
                    break; /* TODO: leer operandos */
                case 0x75:
                    printf("JNE rel8\n");
                    break; /* TODO: leer operandos */
                case 0x76:
                    printf("JBE rel8\n");
                    break; /* TODO: leer operandos */
                case 0x77:
                    printf("JA rel8\n");
                    break; /* TODO: leer operandos */
                case 0x78:
                    printf("JS rel8\n");
                    break; /* TODO: leer operandos */
                case 0x79:
                    printf("JNS rel8\n");
                    break; /* TODO: leer operandos */
                case 0x7A:
                    printf("JP rel8\n");
                    break; /* TODO: leer operandos */
                case 0x7B:
                    printf("JNP rel8\n");
                    break; /* TODO: leer operandos */
                case 0x7C:
                    printf("JL rel8\n");
                    break; /* TODO: leer operandos */
                case 0x7D:
                    printf("JGE rel8\n");
                    break; /* TODO: leer operandos */
                case 0x7E:
                    printf("JLE rel8\n");
                    break; /* TODO: leer operandos */
                case 0x7F:
                    printf("JG rel8\n");
                    break; /* TODO: leer operandos */

                /* --- CADENAS --- */
                case 0xA4:
                    printf("MOVSB\n");
                    break;
                case 0xA5:
                    printf("MOVSD\n");
                    break;
                case 0xA6:
                    printf("CMPSB\n");
                    break;
                case 0xA7:
                    printf("CMPSD\n");
                    break;
                case 0xAA:
                    printf("STOSB\n");
                    break;
                case 0xAB:
                    printf("STOSD\n");
                    break;
                case 0xAC:
                    printf("LODSB\n");
                    break;
                case 0xAD:
                    printf("LODSD\n");
                    break;
                case 0xAE:
                    printf("SCASB\n");
                    break;
                case 0xAF:
                    printf("SCASD\n");
                    break;

                /* --- FLAGS --- */
                case 0x9C:
                    printf("PUSHFD\n");
                    break;
                case 0x9D:
                    printf("POPFD\n");
                    break;
                case 0xF8:
                    printf("CLC\n");
                    break;
                case 0xF9:
                    printf("STC\n");
                    break;
                case 0xFA:
                    printf("CLI\n");
                    break;
                case 0xFB:
                    printf("STI\n");
                    break;
                case 0xFC:
                    printf("CLD\n");
                    break;
                case 0xFD:
                    printf("STD\n");
                    break;

                /* --- INT --- */
                case 0xCC:
                    printf("INT3\n");
                    break;
                case 0xCD:
                    printf("INT imm8\n");
                    break; /* TODO: leer operandos */
                case 0xCF:
                    printf("IRETD\n");
                    break;

                /* --- OTRAS --- */
                case 0x90:
                    printf("NOP\n");
                    break;
                case 0x98:
                    printf("CWDE\n");
                    break;
                case 0x99:
                    printf("CDQ\n");
                    break;
                case 0xC2:
                    printf("RET imm16\n");
                    break; /* TODO: leer operandos */
                case 0xC3:
                    printf("RET\n");
                    break;
                case 0xC9:
                    printf("LEAVE\n");
                    break;
                case 0xF4:
                    printf("HLT\n");
                    break;

                default:
                    printf("db 0x%02x\n", buffer[i]);
                    break;
                }
            }
        }

        if (ferror(f))
        {
            perror("Error al leer");
            fclose(f);
            return;
        }

        fclose(f);
    }
}

int main(int argc, char * argv[])
{

    if (argc != 2)
    {
        printf("error: uso muon <archivo binario>\n");
        return 1;
    }
    else
    {

        abrirbinario(argv[1]);
    }

    return 0;

}
