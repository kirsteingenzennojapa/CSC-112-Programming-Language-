PLAINTALK INTERPRETER - CSC 112 FINAL PROJECT
Author: Kirstein Genzen O. Nojapa

PROJECT SCOPE
PlainTalk is a small interpreted language based on the approved PlainTalk CFG.
It supports the instructor-provided core: print/show statements, integer and
character variable declarations, assignment, and simple arithmetic.

IMPLEMENTATION PHASES
1. Lexical analysis: scanner.l is processed by FLEX (Lex).
2. Syntax analysis: parser.y is processed by BISON (Yacc-compatible parser
   generator). Its productions implement the approved CFG's program,
   statement, and expression structure.
3. Semantic checks: main.c checks declaration-before-use, duplicate
   declarations, initialization-before-use, and assignment type compatibility.
4. Interpretation: main.c evaluates arithmetic expressions and executes show
   statements.

BUILD REQUIREMENTS
Install FLEX, BISON, and GCC and make sure all are available on PATH.
On Windows, use the FLEX Windows / Lex-Yacc environment specified by the
instructor. Open a terminal in this folder and run:
    make

RUN
    ./plaintalk tests/01_hello.pt
    ./plaintalk tests/02_arithmetic.pt
    ./plaintalk tests/03_character.pt

TEST
    make test

LANGUAGE EXAMPLE
    begin
      int x .
      char c .
      set x to 2 + 3 * 4 .
      set c to 'A' .
      show x .
      show c .
      show "Hello, PlainTalk!" .
    end

SUPPORTED RULES
- Keywords: begin, end, int, char, set, to, show
- Statements end with a period (.)
- Operators: +, -, *, /
- Parentheses are supported; multiplication/division have higher precedence
  than addition/subtraction.
- Integer division is used.
- A char variable accepts a character literal; integer expressions cannot be
  assigned to char variables.
- Variables must be declared before use and initialized before reading.

FILES
    scanner.l                         FLEX lexical analyzer
    parser.y                          BISON/Yacc grammar and parser
    main.c, plaintalk.h               AST construction, semantic checks,
                                      expression evaluation, and execution
    PlainTalk_CFG_Approved_Unchanged.pdf  Approved CFG, included unchanged
    tests/                            Sample source programs

NOTE
This package follows the scope in the project instructions you supplied
(print/show, integer and character variables, and simple arithmetic) and the
Lex/Yacc/CFG implementation criterion in the grading rubric. It does not add
float variables because they are not supported by the approved language
grammar.

MIPS64 TRANSLATION
==================

The web IDE generates assembly from the same parsed AST and semantic checks
used by the interpreter. It allocates one data label per declared variable
(`.dword` for `int`, `.byte` for `char`), evaluates arithmetic using
MIPS64 Release 2 instructions, and includes output operations for `show`.
Invalid programs do not receive a translation.

The Binary / Hex / Decimal tab encodes each emitted instruction as its actual
32-bit MIPS instruction word. Decimal is the unsigned decimal value of that
word; it is not the source program's variable value. Directives and labels do
not have instruction encodings. Unsupported instructions are reported instead
of being assigned a fabricated encoding.

The assembly places the declared data area at `0x10010000` and initializes
`r28` to that address with an encodable `lui` instruction before memory access.
This is an explicit educational memory-map convention; a target simulator or
assembler must honor the `.data 0x10010000` directive.
The output uses a simulator-style `syscall` convention: service 1 prints the
64-bit integer value in `r4`, service 11 prints the low byte of `r4` as a
character, and service 10 exits. The 64-bit integer service is an educational
runtime convention; stock SPIM/MARS integer-print services may be limited to
32-bit values. These services are not a Linux MIPS64 ABI.

WEB IDE
========

The project includes a browser IDE and Node.js API at the parent folder.

Requirements:
- Node.js 18 or newer
- Flex
- Bison/Yacc
- GCC

Windows:
This project was tested with the Flex Windows tools in C:\Flex Windows.
Add C:\Flex Windows\Lex\bin, C:\Flex Windows\bison\bin, and
C:\Flex Windows\gcc\bin to PATH, then run from the parent folder:

    npm start

Open http://127.0.0.1:3000 in a browser.

Docker deployment:
    docker build -t plaintalk-ide .
    docker run --rm -p 3000:3000 --read-only --tmpfs /tmp:rw,noexec,nosuid,size=64m plaintalk-ide

Execution:
- The Node API sends source text to a temporary .pt file.
- The server compiles the existing Flex/Bison/C interpreter.
- The existing executable performs parsing, semantic checks, and interpretation.
- Tokens and AST tabs use diagnostic output from the real scanner and parser.
- MIPS64 assembly is generated from the interpreter AST, and machine-code rows
  are encoded from that assembly.

Security limitation:
The current Windows environment does not provide Docker. The local server therefore
uses an isolated temporary directory and process timeout, but does not have the
strong container boundary required for public multi-user deployment. Deploy with
the Docker container for public use and keep a source-size limit, timeout, read-only
filesystem, and process/resource limits in front of the API.

PUBLIC DEPLOYMENT
=================

Vercel does not run the Dockerized native GCC, Flex, Bison, and MIPS pipeline
as a serverless function. Publish the complete Docker application to Render,
Railway, or Fly.io instead. The Dockerfile includes the frontend, API, C interpreter, and MIPS64 encoder.

Recommended Render deployment:
1. Push this project to GitHub.
2. Create a new Render Web Service.
3. Select the repository and choose Docker deployment.
4. Use the included render.yaml blueprint, or set the Dockerfile path manually.
5. Set the service plan and wait for the health check at /api/health.
6. Open the public HTTPS URL supplied by Render.

The server binds to 0.0.0.0 and respects the PORT environment variable.
