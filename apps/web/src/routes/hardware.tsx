// apps/web/src/integrations/mqtt/mqtt-provider.tsx
import { createFileRoute } from "@tanstack/react-router";
import { useEffect, useRef, useState } from "react";
import { toast } from "sonner";
import { useMutation } from "@tanstack/react-query";
import { printTest } from "@/server/print.functions";
import { useMqtt } from "@/integrations/mqtt/mqtt-provider";
import { WatchdogBadge } from "@/components/watchdog-badge";

import {
	Card,
	CardContent,
	CardDescription,
	CardHeader,
	CardTitle,
} from "@/components/ui/card";
import { Switch } from "@/components/ui/switch";
import { Badge } from "@/components/ui/badge";
import { Button } from "@/components/ui/button";
import {
	Table,
	TableBody,
	TableCell,
	TableHead,
	TableHeader,
	TableRow,
} from "@/components/ui/table";
import {
	Cpu,
	Cable,
	Terminal,
	RefreshCw,
	Activity,
	Play,
	Printer,
	Volume2,
	Radio,
	ExternalLink,
} from "lucide-react";

export const Route = createFileRoute("/hardware")({
	component: HardwareTelemetryPage,
});

interface MqttLog {
	id: number;
	time: string;
	topic: string;
	payload: string;
}

function HardwareTelemetryPage() {
	const { isConnected, telemetry, sendCommand, pingHardware, subscribe } =
		useMqtt();

	const [logs, setLogs] = useState<MqttLog[]>([]);
	const [testLogs, setTestLogs] = useState<MqttLog[]>([]);
	const [isRefreshing, setIsRefreshing] = useState(false);
	const logIdRef = useRef(0);

	const testPrintMutation = useMutation({
		mutationFn: () => printTest(),
		onSuccess: (res) => toast.success(res.message),
		onError: (err: any) => toast.error(`Gagal mencetak: ${err.message}`),
	});

	useEffect(() => {
		return subscribe((topic, payload) => {
			const entry: MqttLog = {
				id: ++logIdRef.current,
				time: new Date().toLocaleTimeString("id-ID", { hour12: false }),
				topic,
				payload,
			};

			if (topic.startsWith("swimtimer/test/")) {
				setTestLogs((prev) => [entry, ...prev].slice(0, 10));
			}

			setLogs((prev) => [entry, ...prev].slice(0, 15));
		});
	}, [subscribe]);

	const handleManualPing = () => {
		if (!pingHardware()) return;
		setIsRefreshing(true);
		setTimeout(() => setIsRefreshing(false), 500);
	};

	const handleTestAudio = () => {
		if (sendCommand("TEST_AUDIO")) {
			toast.info("Perintah TEST_AUDIO dikirim ke ESP32.");
		} else {
			toast.error("Broker MQTT tidak terhubung.");
		}
	};

	const toggleMaintenanceMode = (checked: boolean) => {
		const command = checked ? "MAINTENANCE_ON" : "MAINTENANCE_OFF";
		if (sendCommand(command) && !checked) {
			setTestLogs([]);
		}
	};

	const stateBadgeVariant =
		telemetry.currentState === "RUNNING"
			? "default"
			: telemetry.currentState === "READY"
				? "secondary"
				: "outline";

	const hasValidIp =
		telemetry.ip && telemetry.ip !== "-" && telemetry.ip !== "0.0.0.0";

	return (
		<div className="container mx-auto p-6 max-w-6xl space-y-6">
			<div className="flex flex-col md:flex-row md:items-center justify-between gap-4">
				<div>
					<h1 className="text-3xl font-bold tracking-tight">
						Status Perangkat
					</h1>
					<p className="text-muted-foreground mt-1">
						Periksa status koneksi alat dengan server timing.
					</p>
				</div>
				<div className="flex flex-wrap gap-2">
					<Button
						variant="secondary"
						onClick={handleTestAudio}
						disabled={!isConnected || telemetry.currentState === "RUNNING"}
					>
						<Volume2 className="mr-2 h-4 w-4" />
						Test Audio
					</Button>

					<Button
						variant="secondary"
						onClick={() => testPrintMutation.mutate()}
						disabled={testPrintMutation.isPending}
					>
						<Printer className="mr-2 h-4 w-4" />
						{testPrintMutation.isPending ? "Mencetak..." : "Test Print"}
					</Button>

					<Button
						variant="outline"
						onClick={handleManualPing}
						disabled={isRefreshing || !isConnected}
					>
						<RefreshCw
							className={`mr-2 h-4 w-4 ${isRefreshing ? "animate-spin" : ""}`}
						/>
						Ping Perangkat
					</Button>
				</div>
			</div>

			<div className="grid grid-cols-1 md:grid-cols-3 gap-6">
				<Card>
					<CardHeader className="flex flex-row items-center justify-between pb-2">
						<CardTitle className="text-sm font-medium text-muted-foreground">
							Koneksi Broker (WS)
						</CardTitle>
						<Radio
							className={`h-4 w-4 ${isConnected ? "text-green-500" : "text-red-500"}`}
						/>
					</CardHeader>
					<CardContent>
						<div className="text-2xl font-bold">
							{isConnected ? "Terhubung" : "Terputus"}
						</div>
						<p className="text-xs text-muted-foreground mt-1">
							Latency:{" "}
							{telemetry.lastPingMs !== null
								? `${telemetry.lastPingMs}ms`
								: "-"}
						</p>
					</CardContent>
				</Card>

				<Card>
					<CardHeader className="flex flex-row items-center justify-between pb-2">
						<CardTitle className="text-sm font-medium text-muted-foreground">
							Ethernet (W5500)
						</CardTitle>
						<Cable
							className={`h-4 w-4 ${telemetry.ethLink ? "text-green-500" : "text-red-500"}`}
						/>
					</CardHeader>
					<CardContent>
						<div className="text-2xl font-bold">
							{telemetry.ethLink ? "Link UP" : "Link DOWN"} <WatchdogBadge />
						</div>
						<div className="text-xs text-muted-foreground mt-1 font-mono flex items-center gap-1.5">
							<span>IP: {telemetry.ip}</span>
							{hasValidIp && (
								<a
									href={`http://${telemetry.ip}`}
									target="_blank"
									rel="noreferrer"
									className="text-blue-600 hover:underline inline-flex items-center gap-0.5"
									title="Buka halaman konfigurasi ESP32"
								>
									Config <ExternalLink className="h-3 w-3" />
								</a>
							)}
						</div>
					</CardContent>
				</Card>

				<Card>
					<CardHeader className="flex flex-row items-center justify-between pb-2">
						<CardTitle className="text-sm font-medium text-muted-foreground">
							State ESP32
						</CardTitle>
						<Cpu className="h-4 w-4 text-blue-500" />
					</CardHeader>
					<CardContent>
						<div className="flex items-center gap-2">
							<span className="text-2xl font-bold font-mono">
								{telemetry.currentState}
							</span>
							<Badge variant={stateBadgeVariant}>
								{telemetry.isMaintenance ? "TEST" : "LIVE"}
							</Badge>
						</div>
						<p className="text-xs text-muted-foreground mt-1">
							Mode: {telemetry.isMaintenance ? "Maintenance Aktif" : "Normal"}
						</p>
					</CardContent>
				</Card>
			</div>

			<Card
				className={`border-2 transition-colors ${telemetry.isMaintenance ? "border-amber-500 bg-amber-50/10 dark:bg-amber-950/10" : ""}`}
			>
				<CardHeader className="flex flex-row items-center justify-between pb-2">
					<div className="space-y-1 w-[80%]">
						<CardTitle className="text-xl flex items-center gap-2">
							<Activity className="h-5 w-5" /> Mode Pengetesan Fisik
							(Maintenance)
						</CardTitle>
						<CardDescription>
							Aktifkan mode ini untuk menekan tombol Pistol / Lintasan pada alat
							secara langsung. Data akan dicegat dan ditampilkan di sini tanpa
							merusak acara yang berjalan di layar Utama.
						</CardDescription>
					</div>
					<div className="flex items-center space-x-2">
						<span
							className={`text-sm font-medium ${telemetry.isMaintenance ? "text-amber-600 font-bold" : "text-muted-foreground"}`}
						>
							{telemetry.isMaintenance ? "AKTIF" : "NONAKTIF"}
						</span>
						<Switch
							checked={telemetry.isMaintenance}
							onCheckedChange={toggleMaintenanceMode}
							disabled={!isConnected}
						/>
					</div>
				</CardHeader>

				{telemetry.isMaintenance && (
					<CardContent className="pt-4 border-t border-amber-200 dark:border-amber-900/50 mt-2">
						<div className="bg-white dark:bg-black rounded-lg border p-4 min-h-[150px]">
							<h4 className="text-sm font-bold text-amber-700 dark:text-amber-400 mb-3 flex items-center gap-2">
								<Play className="w-4 h-4" /> Hasil Tangkapan Sensor Fisik
							</h4>
							{testLogs.length === 0 ? (
								<p className="text-sm text-muted-foreground italic">
									Menunggu Anda menekan tombol di perangkat...
								</p>
							) : (
								<div className="space-y-2">
									{testLogs.map((log) => (
										<div
											key={log.id}
											className="flex gap-4 items-center text-sm p-2 bg-amber-50 dark:bg-amber-900/20 rounded"
										>
											<span className="font-mono text-muted-foreground whitespace-nowrap">
												{log.time}
											</span>
											<Badge
												variant={
													log.topic.includes("start") ? "default" : "secondary"
												}
											>
												{log.topic.split("/").pop()?.toUpperCase()}
											</Badge>
											<span className="font-mono text-amber-800 dark:text-amber-200">
												{log.payload}
											</span>
										</div>
									))}
								</div>
							)}
						</div>
					</CardContent>
				)}
			</Card>

			<Card>
				<CardHeader>
					<CardTitle className="flex items-center gap-2">
						<Terminal className="h-5 w-5" /> Live Event Logs (15 Pesan Terakhir)
					</CardTitle>
					<CardDescription>
						Menyadap semua komunikasi yang terjadi di topik swimtimer/#
					</CardDescription>
				</CardHeader>
				<CardContent>
					<div className="rounded-md border bg-slate-50 dark:bg-slate-950 max-h-[400px] overflow-y-auto">
						<Table>
							<TableHeader className="sticky top-0 bg-slate-50 dark:bg-slate-950 z-10 shadow-sm">
								<TableRow>
									<TableHead className="w-[100px]">Waktu</TableHead>
									<TableHead className="w-[200px]">Topik</TableHead>
									<TableHead>Payload (JSON)</TableHead>
								</TableRow>
							</TableHeader>
							<TableBody>
								{logs.length === 0 ? (
									<TableRow>
										<TableCell
											colSpan={3}
											className="text-center text-muted-foreground h-24"
										>
											Belum ada lalu lintas data MQTT...
										</TableCell>
									</TableRow>
								) : (
									logs.map((log) => (
										<TableRow
											key={log.id}
											className="font-mono text-xs hover:bg-slate-100 dark:hover:bg-slate-900 transition-colors"
										>
											<TableCell className="text-muted-foreground whitespace-nowrap">
												{log.time}
											</TableCell>
											<TableCell>
												<Badge
													variant={
														log.topic.includes("cmd")
															? "default"
															: log.topic.includes("evt")
																? "secondary"
																: "outline"
													}
													className="font-normal rounded-sm"
												>
													{log.topic}
												</Badge>
											</TableCell>
											<TableCell className="text-blue-600 dark:text-blue-400 break-all">
												{log.payload}
											</TableCell>
										</TableRow>
									))
								)}
							</TableBody>
						</Table>
					</div>
				</CardContent>
			</Card>
		</div>
	);
}
