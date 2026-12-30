import { describe, expect, it, vi } from "vitest";
import {
  reconcileDraft,
  reduceNavigation,
  reducePrefix,
  reduceSubmission,
} from "./match-state";
import { actionSchema, checkResponse } from "./protocol";
import { createRoomData } from "./room-data";

describe("revisioned match state", () => {
  it("retains the longest legal draft prefix after a reconnect", async () => {
    const query = vi.fn(async (prefix: string[]) => ({
      revision: 3,
      complete: false,
      options: prefix.length === 2 ? [] : [{ value: "B2", label: "Choose B2" }],
    }));
    expect(await reconcileDraft(["A1", "B1"], query, () => true)).toEqual({
      prefix: ["A1"],
      reply: {
        revision: 3,
        complete: false,
        options: [{ value: "B2", label: "Choose B2" }],
      },
    });
    expect(query).toHaveBeenCalledTimes(2);
  });

  it("discards superseded choice responses and keeps coordinates aligned when removing a choice", async () => {
    const isCurrent = vi.fn().mockReturnValueOnce(true).mockReturnValue(false);
    await expect(
      reconcileDraft(
        ["A1"],
        async () => ({ revision: 2, complete: true, options: [] }),
        isCurrent,
      ),
    ).resolves.toBeNull();
    expect(
      reducePrefix(
        {
          prefix: ["A1", "B1", "C1"],
          labels: ["a", "b", "c"],
          sites: ["A1", "B1", "C1"],
        },
        {
          type: "remove",
          index: 1,
        },
      ),
    ).toEqual({
      prefix: ["A1", "C1"],
      labels: ["a", "c"],
      sites: ["A1", "C1"],
    });
  });

  it("keeps selection when navigating and closes the phone menu on explicit tab selection", () => {
    const state = reduceNavigation(
      { tab: "Board", selected: "A1", phoneMenu: true },
      {
        type: "tab",
        tab: "Players",
        closeMenu: true,
      },
    );
    expect(state).toEqual({ tab: "Players", selected: "A1", phoneMenu: false });
  });

  it("retries an uncertain submission with the same id at the same revision", () => {
    const generateId = vi
      .fn()
      .mockReturnValueOnce("first-id")
      .mockReturnValueOnce("second-id");
    const first = reduceSubmission(null, {
      type: "stage",
      command: "march",
      args: ["A1", "B1", "2"],
      revision: 7,
      generateId,
    });
    expect(actionSchema.parse(first).id).toBe("first-id");
    const retry = reduceSubmission(first, {
      type: "stage",
      command: "march",
      args: ["A1", "B1", "2"],
      revision: 7,
      generateId,
    });
    expect(retry).toBe(first);
    expect(
      reduceSubmission(retry, { type: "revision", revision: 8 }),
    ).toBeNull();
    const later = reduceSubmission(retry, {
      type: "stage",
      command: "march",
      args: ["A1", "B1", "1"],
      revision: 7,
      generateId,
    });
    expect(later?.id).toBe("second-id");
  });
});

describe("room protocol", () => {
  const path = "/api/v1/rooms/0123456789abcdef0123456789abcdef";
  it("allows known choice menu and guided response variants", () => {
    expect(
      checkResponse(
        path + "/choices",
        { revision: 3 },
        { revision: 3, actions: ["move"] },
      ),
    ).toBeDefined();
    expect(
      checkResponse(
        path + "/choices",
        { revision: 3, command: "move" },
        {
          revision: 3,
          complete: false,
          options: [{ value: "B1", site: "B1", label: "B1 · Network" }],
        },
      ),
    ).toBeDefined();
    expect(() =>
      checkResponse(
        path + "/choices",
        { revision: 3, command: "move" },
        {
          revision: 3,
          complete: false,
          options: [{ value: "B1" }],
        },
      ),
    ).toThrow(/response could not be read/);
  });

  it("deduplicates reads and drops cache data on identity changes", async () => {
    const read = vi
      .fn()
      .mockResolvedValueOnce({ data: { revision: 4, seat: 1, started: true } })
      .mockResolvedValueOnce({ data: { revision: 2, seat: 1, started: true } })
      .mockResolvedValueOnce({ data: { revision: 1, seat: 2, started: true } });
    const room = createRoomData("mock-room", read);
    const [first, simultaneous] = await Promise.all([
      room.lobby(),
      room.lobby(),
    ]);
    expect(first).toEqual(simultaneous);
    expect(read).toHaveBeenCalledTimes(1);
    expect((await room.lobby()).revision).toBe(4);
    room.updateIdentity("new-account");
    expect((await room.lobby()).seat).toBe(2);
    expect(read).toHaveBeenCalledTimes(3);
    room.clear();
  });
});
