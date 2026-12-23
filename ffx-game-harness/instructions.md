ffx-game-harness drives and observes the live FFX + UE5 pair for the ffx-ue5-bridge mod. FFX is the oracle: checks compare
what UE5 does against what FFX did, frame by frame. Time is game ticks (30 per second), never seconds.

Before your first harness call, load the ffx-game-harness skill (.claude/skills/ffx-game-harness/SKILL.md in the
repo): it holds the test loop and the rules for sharing the harness with the user and other agents. Each tool's
description holds that tool's detail. The tools follow the harness daemon, so they can change mid-session.
