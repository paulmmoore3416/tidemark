# Local AI copilot

The copilot is **off until you set an endpoint**. It speaks the OpenAI-compatible chat API, so it
works with:

| Server | Endpoint |
|---|---|
| Ollama | `http://localhost:11434/v1` |
| llama.cpp server | `http://localhost:8080/v1` |
| LM Studio | `http://localhost:1234/v1` |
| vLLM, LocalAI, or a model on another machine in your tailnet | `http://100.x.y.z:<port>/v1` |

## Set it up with Ollama

```sh
curl -fsSL https://ollama.com/install.sh | sh     # or: omarchy-pkg-add ollama
ollama pull llama3.2
```

Then, in **Settings › Local AI copilot**, set the endpoint to `http://localhost:11434/v1` and the
model to `llama3.2`.

## What it does

| Where | What |
|---|---|
| Journal › ⋯ › **Reflect with AI** | One sentence on what seems to matter in the entry, and three questions to go deeper |
| Insights › **AI review** | A weekly review: highlights, themes, what gave and drained energy, and one suggestion |
| Insights › **Ask your journal** | Answers a question from your entries, citing dates. Full-text search picks the entries it reads. |
| Planner › **Ask AI** | The three priorities, what to drop, and which day is overloaded |
| CLI | `tidemark ask "when did I last feel rested?"`, `tidemark digest --ai` |

## Privacy

- Only the text needed for each request is sent: one entry, or the week's entries, capped in length.
- Locked (encrypted) and sealed entries are never sent.
- If the endpoint isn't on this machine, your LAN or your tailnet, Settings shows a warning. A
  hosted API works, but your text then leaves your devices.
