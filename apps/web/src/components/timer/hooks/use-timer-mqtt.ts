// apps/web/src/components/timer/hooks/use-timer-mqtt.ts
import { useEffect, useRef } from "react";
import { MQTT_TOPICS, useMqtt } from "@/integrations/mqtt/mqtt-provider";
import type { Lane } from "../types";

interface Options {
	lanesRef: React.RefObject<Lane[]>;
	onStart: () => void;
	onLap: (lane: number, elapsedMs: number, athleteName: string) => void;
	onStop: () => void;
	onFinish: () => void;
}

export function useTimerMqtt({
	lanesRef,
	onStart,
	onLap,
	onStop,
	onFinish,
}: Options) {
	const { subscribe } = useMqtt();

	const callbacksRef = useRef({ onStart, onLap, onStop, onFinish });
	callbacksRef.current = { onStart, onLap, onStop, onFinish };

	useEffect(() => {
		return subscribe((topic, raw) => {
			try {
				const cb = callbacksRef.current;

				if (topic === MQTT_TOPICS.EVT_START) {
					cb.onStart();
				} else if (topic === MQTT_TOPICS.EVT_LAP) {
					const data = JSON.parse(raw);
					if (data.lane && data.elapsed_ms !== undefined) {
						const athlete = lanesRef.current.find(
							(l) => l.laneNumber === data.lane,
						);
						const athleteName = athlete?.athleteName || "Peserta";
						cb.onLap(data.lane, data.elapsed_ms, athleteName);
					}
				} else if (topic === MQTT_TOPICS.CMD_CONTROL) {
					const payload = JSON.parse(raw);
					if (payload.command === "STOP") {
						cb.onStop();
					}
				} else if (topic === MQTT_TOPICS.EVT_RACE_FINISH) {
					cb.onFinish();
				}
			} catch (err) {
				console.warn("Gagal memproses pesan MQTT:", err);
			}
		});
	}, [subscribe, lanesRef]);
}
