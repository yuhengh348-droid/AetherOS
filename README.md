# AetherOS

AetherOS is an experimental, AI-oriented operating-system project.

## Project status

**Stage 0 — Development foundation (v0.5.0).** The current code is a C command-line prototype running on Linux/WSL with system inspection, process monitoring, and an integrated HTTP AI service client. It is not a bootable operating system yet and does not replace the Linux kernel.

The first goal is to build a reliable C foundation, then add system services and AI integration in small, testable stages.

## Requirements

- Linux or WSL2
- GCC or Clang
- GNU Make

On Ubuntu / Debian in WSL:

```bash
sudo apt update
sudo apt install build-essential git
```

## Build, test, and run

```bash
make
make test
./build/aetheros
```

## Available commands

- Core shell: `help`, `about`, `status`, `version`, `clear`, `exit`, `quit`
- System info: `system`, `cpu`, `memory`, `kernel`, `uptime`
- Process management & monitoring: `processes`, `process PID`, `process-count`, `top`, `process-memory`, `process-search NAME`, `watch PID`
- AI client: `ai-status`, `ai-config`, `ai-models`, `ai PROMPT`, `ai-sys PROMPT`

## AI service integration

The AI client uses standard POSIX TCP sockets with zero external library dependencies and supports:

- **Ollama** (`provider ollama`, default `http://127.0.0.1:11434`, model `llama3.2`)
- **OpenAI-compatible HTTP endpoints** (`provider openai`, e.g., `llama-server`, `vLLM`, `LM Studio`, `LocalAI`)

Configure at runtime via `ai-config` or with environment variables:

```bash
export AETHEROS_AI_API=ollama          # or openai
export AETHEROS_AI_URL=http://127.0.0.1:11434
export AETHEROS_AI_MODEL=llama3.2
export AETHEROS_AI_API_KEY=...         # optional (or OPENAI_API_KEY)
```

Use `ai-sys PROMPT` to attach live host telemetry (CPU, kernel, memory, uptime, process count) to your query.

## Planned direction

1. C core and command interface
2. Hardware and system information layer
3. Service manager and process-management experiments
4. AI service client and model integration
5. Optional bootable Linux-based image, built on an existing Linux kernel

AI inference may use a separate local runtime or a remote model service; the OS core will remain primarily C.

## License

No license has been selected yet. All rights are reserved unless a license is added.
