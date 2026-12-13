# Plan your week with Tide Planner

## Give it good inputs

| Habit | Why |
|---|---|
| Estimate tasks: `~45m`, `~2h` | The planner reserves that much time. Tasks without an estimate count as 30 minutes. |
| Set deadlines: `by friday` | Urgency grows as the deadline nears, and lateness is flagged. |
| Mark energy: `^deep` or `^light` | Deep work goes into your peak hours, and light work stays out of them. |
| Set priority: `!high` | It outranks everything except deadlines that are close. |
| Keep events in the calendar | Busy time is subtracted, with buffers either side. |

## Tune it to you

Under **Settings › Planner**:

| Setting | Default |
|---|---|
| Workday | 09:00–17:30 |
| Peak energy | 09:00–12:00 |
| Workdays | `1,2,3,4,5` (Monday to Friday) |
| Buffer between blocks | 10 minutes |
| Longest block | 90 minutes |
| Plan ahead | 7 days |

Not sure when your peak is? Look at **Insights**: rate your energy in entries for a couple of
weeks, and the weekday pattern shows when it's highest.

## The daily loop

1. In the morning, press **Plan my day** on Today. It plans and applies in one step.
2. Work through the green focus blocks. Each one sends a notification when it starts. Use the
   focus timer to log the time.
3. When plans change, add the new event, or press `Space` and type it, and re-plan. Only what has
   to move, moves.

## Reading the result

- **At risk**: part of the task lands after its deadline. Re-prioritize, push the deadline, or cut
  scope.
- **Won't fit**: there's no room in the horizon. Extend *Plan ahead*, or drop something.
- **Ask AI** (if [local AI](local-ai.md) is set up) suggests the three things that matter most,
  what to drop, and which day is overloaded.

From a terminal: `tidemark plan` previews, `tidemark plan --apply` saves, and `--json` prints the
result for scripts.
