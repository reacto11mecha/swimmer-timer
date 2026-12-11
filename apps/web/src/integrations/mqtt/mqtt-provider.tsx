// apps/web/src/integrations/mqtt/mqtt-provider.tsx
import {
	createContext,
	useCallback,
	useContext,
	useEffect,
	useRef,
	useState,
} from "react";
import mqtt, { type MqttClient } from "mqtt";

export const MQTT_TOPICS = {
	TELEMETRY: "swimtimer/telemetry",
	CMD_CONTROL: "swimtimer/cmd/control",
	CMD_SETUP: "swimtimer/cmd/setup",
	CMD_PING: "swimtimer/cmd/ping",
	EVT_START: "swimtimer/evt/start",
	EVT_LAP: "swimtimer/evt/lap",
	EVT_PONG: "swimtimer/evt/pong",
	EVT_RACE_FINISH: "swimtimer/evt/race/finish",
	TEST_START: "swimtimer/test/start",
	TEST_LAP: "swimtimer/test/lap",
	TEST_WILDCARD: "swimtimer/test/#",
	EVT_WILDCARD: "swimtimer/evt/#",
	CMD_WILDCARD: "swimtimer/cmd/#",
} as const;

// Hanya topik yang sumber aslinya dari ESP32
const ESP_ORIGIN_TOPICS = new Set<string>([
	MQTT_TOPICS.TELEMETRY,
	MQTT_TOPICS.EVT_START,
	MQTT_TOPICS.EVT_LAP,
	MQTT_TOPICS.EVT_PONG,
	MQTT_TOPICS.TEST_START,
	MQTT_TOPICS.TEST_LAP,
]);

export type HardwareState = "READY" | "RUNNING" | "STOPPED" | "UNKNOWN";

export type HardwareCommand =
	| "STOP"
	| "RESET"
	| "MAINTENANCE_ON"
	| "MAINTENANCE_OFF"
	| "TEST_AUDIO";

export interface HardwareTelemetry {
	ethLink: boolean;
	ip: string;
	currentState: HardwareState;
	isMaintenance: boolean;
	lastPingMs: number | null;
	lastReceivedAt: number | null;
}

export type MqttMessageListener = (topic: string, payload: string) => void;

interface MqttContextValue {
	isConnected: boolean;
	telemetry: HardwareTelemetry;
	publish: (
		topic: string,
		payload: string | Record<string, unknown>,
	) => boolean;
	sendCommand: (command: HardwareCommand) => boolean;
	pingHardware: () => boolean;
	setAudioVolume: (volume: number) => boolean;
	subscribe: (listener: MqttMessageListener) => () => void;
}

const INITIAL_TELEMETRY: HardwareTelemetry = {
	ethLink: false,
	ip: "-",
	currentState: "UNKNOWN",
	isMaintenance: false,
	lastPingMs: null,
	lastReceivedAt: null,
};

const MqttContext = createContext<MqttContextValue | null>(null);

export function MqttProvider({ children }: { children: React.ReactNode }) {
	const [isConnected, setIsConnected] = useState(false);
	const [telemetry, setTelemetry] =
		useState<HardwareTelemetry>(INITIAL_TELEMETRY);

	const clientRef = useRef<MqttClient | null>(null);
	const listenersRef = useRef<Set<MqttMessageListener>>(new Set());

	useEffect(() => {
		const wsUrl =
			import.meta.env.VITE_MQTT_WS_URL ||
			`ws://${window.location.hostname}:9001`;

		const client = mqtt.connect(wsUrl, {
			clientId: `swimtimer_web_${Math.random().toString(16).slice(2, 8)}`,
			keepalive: 30,
			reconnectPeriod: 2000,
		});

		clientRef.current = client;

		client.on("connect", () => {
			setIsConnected(true);
			client.subscribe([
				MQTT_TOPICS.TELEMETRY,
				MQTT_TOPICS.EVT_WILDCARD,
				MQTT_TOPICS.CMD_WILDCARD,
				MQTT_TOPICS.TEST_WILDCARD,
			]);
		});

		client.on("message", (topic, message) => {
			const payload = message.toString();

			if (ESP_ORIGIN_TOPICS.has(topic)) {
				const now = Date.now();

				if (topic === MQTT_TOPICS.TELEMETRY) {
					try {
						const data = JSON.parse(payload);
						setTelemetry((prev) => ({
							...prev,
							ethLink:
								typeof data.eth_link === "boolean"
									? data.eth_link
									: prev.ethLink,
							ip: typeof data.ip === "string" ? data.ip : prev.ip,
							currentState: data.current_state ?? prev.currentState,
							isMaintenance: Boolean(data.is_maintenance),
							lastReceivedAt: now,
						}));
					} catch (err) {
						console.error("[MQTT] Gagal parse telemetri:", err);
					}
				} else if (topic === MQTT_TOPICS.EVT_PONG) {
					try {
						const data = JSON.parse(payload);
						const latency =
							typeof data.timestamp === "number"
								? Math.max(0, now - data.timestamp)
								: undefined;
						setTelemetry((prev) => ({
							...prev,
							lastPingMs: latency ?? prev.lastPingMs,
							lastReceivedAt: now,
						}));
					} catch (err) {
						console.error("[MQTT] Gagal parse pong:", err);
					}
				} else {
					// evt/start, evt/lap, test/start, test/lap -> reset WDT saja
					setTelemetry((prev) => ({ ...prev, lastReceivedAt: now }));
				}
			}

			// Tetap teruskan semua pesan ke listener aktif
			for (const listener of listenersRef.current) {
				listener(topic, payload);
			}
		});

		client.on("close", () => setIsConnected(false));
		client.on("offline", () => setIsConnected(false));
		client.on("error", (err) => {
			console.error("[MQTT] WebSocket Error:", err);
		});

		return () => {
			client.end(true);
			clientRef.current = null;
		};
	}, []);

	const publish = useCallback(
		(topic: string, payload: string | Record<string, unknown>) => {
			const client = clientRef.current;
			if (!client || !client.connected) return false;
			const body =
				typeof payload === "string" ? payload : JSON.stringify(payload);
			client.publish(topic, body);
			return true;
		},
		[],
	);

	const sendCommand = useCallback(
		(command: HardwareCommand) => publish(MQTT_TOPICS.CMD_CONTROL, { command }),
		[publish],
	);

	const pingHardware = useCallback(
		() => publish(MQTT_TOPICS.CMD_PING, { timestamp: Date.now() }),
		[publish],
	);

	const setAudioVolume = useCallback(
		(volume: number) => {
			const clamped = Math.max(0, Math.min(100, Math.round(volume)));
			return publish(MQTT_TOPICS.CMD_SETUP, { volume: clamped });
		},
		[publish],
	);

	const subscribe = useCallback((listener: MqttMessageListener) => {
		listenersRef.current.add(listener);
		return () => {
			listenersRef.current.delete(listener);
		};
	}, []);

	return (
		<MqttContext.Provider
			value={{
				isConnected,
				telemetry,
				publish,
				sendCommand,
				pingHardware,
				setAudioVolume,
				subscribe,
			}}
		>
			{children}
		</MqttContext.Provider>
	);
}

export function useMqtt() {
	const ctx = useContext(MqttContext);
	if (!ctx) {
		throw new Error("useMqtt harus digunakan di dalam <MqttProvider>");
	}
	return ctx;
}
