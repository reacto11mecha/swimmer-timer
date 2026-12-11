// components/timer/hooks/use-hardware-telemetry.ts
import { useEffect, useState } from "react";
import { type HardwareState, useMqtt } from "@/integrations/mqtt/mqtt-provider";

export interface TelemetryState {
	isConnected: boolean;
	ethLink: boolean;
	ip: string;
	currentState: HardwareState;
	isMaintenance: boolean;
	lastPingMs: number | null;
	secondsSinceLastMsg: number | null;
}

export function useHardwareTelemetry(): TelemetryState {
	const { isConnected, telemetry } = useMqtt();
	const [secondsSinceLastMsg, setSecondsSinceLastMsg] = useState<number | null>(
		null,
	);

	useEffect(() => {
		if (telemetry.lastReceivedAt === null) {
			setSecondsSinceLastMsg(null);
			return;
		}

		setSecondsSinceLastMsg(0);
		const interval = setInterval(() => {
			if (telemetry.lastReceivedAt !== null) {
				setSecondsSinceLastMsg((Date.now() - telemetry.lastReceivedAt) / 1000);
			}
		}, 100);

		return () => clearInterval(interval);
	}, [telemetry.lastReceivedAt]);

	return {
		isConnected,
		ethLink: telemetry.ethLink,
		ip: telemetry.ip,
		currentState: telemetry.currentState,
		isMaintenance: telemetry.isMaintenance,
		lastPingMs: telemetry.lastPingMs,
		secondsSinceLastMsg,
	};
}
