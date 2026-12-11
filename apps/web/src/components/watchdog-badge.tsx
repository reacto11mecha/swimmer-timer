// apps/web/src/integrations/mqtt/mqtt-provider.tsx
import { Radio } from "lucide-react";
import { useHardwareTelemetry } from "@/components/timer/hooks/use-hardware-telemetry";

const getWatchdogStyle = (seconds: number | null) => {
	if (seconds === null) {
		return "text-muted-foreground bg-slate-100 dark:bg-slate-800 border-slate-200 dark:border-slate-700";
	}
	if (seconds < 4) {
		return "text-green-700 dark:text-green-400 bg-green-50 dark:bg-green-950/50 border-green-300 dark:border-green-800";
	}
	if (seconds <= 8) {
		return "text-orange-700 dark:text-orange-400 bg-orange-50 dark:bg-orange-950/50 border-orange-300 dark:border-orange-800";
	}
	return "text-red-700 dark:text-red-400 bg-red-50 dark:bg-red-950/50 border-red-300 dark:border-red-800 animate-pulse";
};

export function WatchdogBadge() {
	const { secondsSinceLastMsg } = useHardwareTelemetry();

	return (
		<div
			className={`inline-flex items-center gap-1.5 px-2.5 py-0.5 rounded-full border text-xs font-mono font-semibold tabular-nums transition-colors ${getWatchdogStyle(
				secondsSinceLastMsg,
			)}`}
			title="Waktu sejak data terakhir dari ESP32 diterima"
		>
			<Radio className="w-3 h-3" />
			<span>
				{secondsSinceLastMsg !== null
					? secondsSinceLastMsg > 99.9
						? ">99s"
						: `${secondsSinceLastMsg.toFixed(1)}s`
					: "--.-s"}
			</span>
		</div>
	);
}
