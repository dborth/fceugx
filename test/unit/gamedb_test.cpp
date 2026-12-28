// Host test for source/gamedb.cpp: make -C test/unit
#include <assert.h>
#include <stdio.h>

#include "../../source/gamedb.cpp"

static void expect(const char * game, uint32_t crc, int players, int pads, GameDevice device, int port)
{
	const GameDbRecord p = GameDbLookup(crc);
	if(p.players != players || p.padPorts != pads || p.device != device || p.devicePort != port)
	{
		printf("FAIL %s (%08X): got %d players, %d pads, device %d, port %d\n", game, (unsigned)crc,
			p.players, p.padPorts, (int)p.device, p.devicePort);
		assert(false);
	}
}

int main()
{
	const size_t count = std::end(gameDbEntries) - std::begin(gameDbEntries);
	const size_t profiles = std::end(gameDbProfiles) - std::begin(gameDbProfiles);

	for(size_t i = 0; i < count; i++)
	{
		assert((gameDbEntries[i] & 0xFF) < profiles);
		assert(i == 0 || (gameDbEntries[i - 1] >> 8) < (gameDbEntries[i] >> 8));
	}
	assert(std::is_sorted(std::begin(gameDbDefaults), std::end(gameDbDefaults)));
	for(uint32_t crc : gameDbDefaults)
		if(crc) expect("colliding default", crc, 0, 2, GameDevice::Pad, 0);

	expect("Duck Hunt (World)", 0x24598791, 1, 1, GameDevice::Zapper, 2);
	expect("Gauntlet II (USA)", 0x1B71CCDB, 4, 4, GameDevice::Pad, 0);
	expect("Super Mario Bros. (World)", 0xD445F698, 0, 2, GameDevice::Pad, 0);
	expect("Super Mario Bros. + Duck Hunt (USA)", 0xD26EFD78, 2, 2, GameDevice::Zapper, 2);
	expect("Metroid (USA)", 0x70080810, 1, 1, GameDevice::Pad, 0);
	expect("Bomberman II (USA)", 0x1EBB5B42, 3, 4, GameDevice::Pad, 0);
	expect("unknown ROM", 0x00000000, 0, 2, GameDevice::Pad, 0);
	expect("unknown ROM", 0xFFFFFFFF, 0, 2, GameDevice::Pad, 0);

	printf("gamedb: %u entries OK\n", (unsigned)count);
	return 0;
}
