using Microsoft.Win32;
using System.Collections.ObjectModel;
using System.Diagnostics;
using System.IO;
using System.Media;
using System.Net;
using System.Net.Sockets;
using System.Text;
using System.Text.Json;
using System.Windows;
using System.Windows.Media;
using System.Windows.Shapes;
using System.Windows.Threading;

namespace SwordSoundWindows;

public partial class MainWindow : Window
{
    private const int MaxSamples = 420;
    private const int MaxLogs = 300;

    private readonly ObservableCollection<string> _logs = [];
    private readonly List<MotionSample> _samples = [];
    private readonly DispatcherTimer _renderTimer;
    private readonly DispatcherTimer _configDebounceTimer;
    private readonly Stopwatch _rateClock = Stopwatch.StartNew();

    private UdpClient? _udp;
    private CancellationTokenSource? _cts;
    private string? _soundPath;
    private uint? _lastSeq;
    private long _packetCount;
    private long _lostCount;
    private long _rateWindowPackets;
    private double _lastGyro;
    private double _lastAccel;
    private double _lastJerk;
    private IPAddress? _deviceAddress;
    private int _listenPort;

    public MainWindow()
    {
        InitializeComponent();
        LogList.ItemsSource = _logs;

        _renderTimer = new DispatcherTimer { Interval = TimeSpan.FromMilliseconds(33) };
        _renderTimer.Tick += (_, _) => Render();
        _renderTimer.Start();

        _configDebounceTimer = new DispatcherTimer { Interval = TimeSpan.FromMilliseconds(180) };
        _configDebounceTimer.Tick += (_, _) =>
        {
            _configDebounceTimer.Stop();
            if (AutoSendConfigBox.IsChecked == true)
            {
                _ = SendConfigAsync();
            }
        };

        ThresholdSlider_ValueChanged(this, new RoutedPropertyChangedEventArgs<double>(0, 0));
    }

    private async void StartButton_Click(object sender, RoutedEventArgs e)
    {
        if (!int.TryParse(PortBox.Text, out var port) || port <= 0 || port > 65535)
        {
            AddLog("Invalid UDP port.");
            return;
        }

        StopReceiver();
        _cts = new CancellationTokenSource();
        _udp = new UdpClient(port) { EnableBroadcast = true };
        _listenPort = port;
        StartButton.IsEnabled = false;
        StopButton.IsEnabled = true;
        PortBox.IsEnabled = false;
        StatusText.Text = $"Listening on UDP {port}";
        AddLog($"Listening on UDP {port}");

        try
        {
            await ReceiveLoop(_cts.Token);
        }
        catch (OperationCanceledException)
        {
        }
        catch (ObjectDisposedException)
        {
        }
        catch (Exception ex)
        {
            AddLog($"Receiver error: {ex.Message}");
        }
    }

    private void StopButton_Click(object sender, RoutedEventArgs e)
    {
        StopReceiver();
    }

    private void StopReceiver()
    {
        _cts?.Cancel();
        _udp?.Dispose();
        _udp = null;
        _cts = null;
        StartButton.IsEnabled = true;
        StopButton.IsEnabled = false;
        PortBox.IsEnabled = true;
        StatusText.Text = "Stopped";
    }

    private async Task ReceiveLoop(CancellationToken token)
    {
        while (!token.IsCancellationRequested && _udp is not null)
        {
            var result = await _udp.ReceiveAsync(token);
            var text = Encoding.UTF8.GetString(result.Buffer);
            await Dispatcher.InvokeAsync(() => HandlePacket(text, result.RemoteEndPoint));
        }
    }

    private void HandlePacket(string text, IPEndPoint source)
    {
        try
        {
            using var doc = JsonDocument.Parse(text);
            var root = doc.RootElement;
            var type = GetString(root, "type", "unknown");
            var seq = GetUInt(root, "seq", 0);
            var ms = GetUInt(root, "ms", 0);
            var gyro = GetDouble(root, "gyro");
            var accel = GetDouble(root, "accel");
            var jerk = GetDouble(root, "jerk");
            var power = GetDouble(root, "power");

            _packetCount++;
            _rateWindowPackets++;
            TrackSequence(seq);
            _deviceAddress = source.Address;
            SourceText.Text = $"Source: {source.Address}:{source.Port}";
            DeviceMsText.Text = ms.ToString();

            _lastGyro = gyro;
            _lastAccel = accel;
            _lastJerk = jerk;
            _samples.Add(new MotionSample(DateTime.UtcNow, gyro, accel, jerk));
            if (_samples.Count > MaxSamples)
            {
                _samples.RemoveRange(0, _samples.Count - MaxSamples);
            }

            if (type == "config_ack")
            {
                ConfigStatusText.Text = $"Device applied thresholds at {DateTime.Now:HH:mm:ss}";
            }
            else if (type != "telemetry")
            {
                LastEventText.Text = $"{type} {power:0.00}";
                AddLog($"{DateTime.Now:HH:mm:ss.fff} {type.ToUpperInvariant(),-9} seq={seq} gyro={gyro:0.0} accel={accel:0.00} jerk={jerk:0.0} power={power:0.00}");
                PlayForEvent(type, power);
            }
        }
        catch (JsonException)
        {
            AddLog($"Bad JSON: {text}");
        }
    }

    private void TrackSequence(uint seq)
    {
        if (_lastSeq is not null && seq > _lastSeq.Value + 1)
        {
            _lostCount += seq - _lastSeq.Value - 1;
        }
        _lastSeq = seq;
    }

    private void Render()
    {
        PacketsText.Text = _packetCount.ToString();
        LostText.Text = _lostCount.ToString();
        LiveValuesText.Text = $"gyro {_lastGyro:0.0} dps | accel {_lastAccel:0.00} g | jerk {_lastJerk:0.0}";

        if (_rateClock.ElapsedMilliseconds >= 1000)
        {
            RateText.Text = $"{_rateWindowPackets} /s";
            _rateWindowPackets = 0;
            _rateClock.Restart();
        }

        var swingActive = _lastGyro >= SwingThresholdSlider.Value;
        SwingIndicator.Background = new SolidColorBrush(swingActive ? Color.FromRgb(72, 170, 255) : Color.FromRgb(37, 48, 58));

        DrawGraph();
    }

    private void DrawGraph()
    {
        var width = GraphCanvas.ActualWidth;
        var height = GraphCanvas.ActualHeight;
        if (width <= 10 || height <= 10 || _samples.Count < 2)
        {
            return;
        }

        GraphCanvas.Children.Clear();
        for (var i = 1; i < 4; i++)
        {
            var y = height * i / 4.0;
            GraphCanvas.Children.Add(new Line
            {
                X1 = 0,
                X2 = width,
                Y1 = y,
                Y2 = y,
                Stroke = new SolidColorBrush(Color.FromRgb(38, 46, 56)),
                StrokeThickness = 1
            });
        }

        AddPolyline(width, height, _samples.Select(s => Math.Min(s.Gyro / 800.0, 1.0)), Color.FromRgb(72, 170, 255));
        AddPolyline(width, height, _samples.Select(s => Math.Min(s.Accel / 4.0, 1.0)), Color.FromRgb(96, 218, 148));
        AddPolyline(width, height, _samples.Select(s => Math.Min(s.Jerk / 80.0, 1.0)), Color.FromRgb(255, 186, 73));
    }

    private void AddPolyline(double width, double height, IEnumerable<double> values, Color color)
    {
        var points = values.ToArray();
        if (points.Length < 2) return;

        var polyline = new Polyline
        {
            Stroke = new SolidColorBrush(color),
            StrokeThickness = 2
        };

        for (var i = 0; i < points.Length; i++)
        {
            var x = points.Length == 1 ? 0 : i * width / (points.Length - 1);
            var y = height - Math.Clamp(points[i], 0.0, 1.0) * height;
            polyline.Points.Add(new Point(x, y));
        }

        GraphCanvas.Children.Add(polyline);
    }

    private void ChooseSound_Click(object sender, RoutedEventArgs e)
    {
        var dialog = new OpenFileDialog
        {
            Filter = "Wave files (*.wav)|*.wav|All files (*.*)|*.*",
            Title = "Choose trigger sound"
        };

        if (dialog.ShowDialog(this) == true)
        {
            _soundPath = dialog.FileName;
            SoundPathBox.Text = _soundPath;
            AddLog($"Sound: {_soundPath}");
        }
    }

    private void TestSound_Click(object sender, RoutedEventArgs e)
    {
        PlaySound(0.7);
    }

    private void PlayForEvent(string type, double power)
    {
        if (type == "swing" && PlaySwingBox.IsChecked == true)
        {
            PlaySound(power);
        }
    }

    private void PlaySound(double power)
    {
        if (!string.IsNullOrWhiteSpace(_soundPath) && File.Exists(_soundPath))
        {
            try
            {
                using var player = new SoundPlayer(_soundPath);
                player.Play();
                return;
            }
            catch (Exception ex)
            {
                AddLog($"Sound error: {ex.Message}");
            }
        }

        var freq = 420 + (int)(Math.Clamp(power, 0.0, 1.0) * 700);
        _ = Task.Run(() => Console.Beep(freq, 45));
    }

    private void ThresholdSlider_ValueChanged(object sender, RoutedPropertyChangedEventArgs<double> e)
    {
        if (SwingThresholdLabel is null || CooldownLabel is null) return;
        SwingThresholdLabel.Text = $"Swing gyro: {SwingThresholdSlider.Value:0} dps";
        CooldownLabel.Text = $"Cooldown: {CooldownSlider.Value:0} ms";
        _configDebounceTimer?.Stop();
        _configDebounceTimer?.Start();
    }

    private async void SendConfig_Click(object sender, RoutedEventArgs e)
    {
        await SendConfigAsync();
    }

    private async Task SendConfigAsync()
    {
        if (_deviceAddress is null)
        {
            ConfigStatusText.Text = "No AtomS3R packet received yet.";
            return;
        }

        if (_udp is null)
        {
            ConfigStatusText.Text = "Start UDP listener first.";
            return;
        }

        var json = JsonSerializer.Serialize(new
        {
            type = "config",
            swing = Math.Round(SwingThresholdSlider.Value, 1),
            cooldown = Math.Round(CooldownSlider.Value, 0)
        });
        var bytes = Encoding.UTF8.GetBytes(json);
        await _udp.SendAsync(bytes, bytes.Length, new IPEndPoint(_deviceAddress, _listenPort));
        ConfigStatusText.Text = $"Sent to {_deviceAddress}:{_listenPort} at {DateTime.Now:HH:mm:ss}";
        AddLog($"CONFIG    swing={SwingThresholdSlider.Value:0.0} cooldown={CooldownSlider.Value:0}");
    }

    private void AddLog(string line)
    {
        _logs.Insert(0, line);
        while (_logs.Count > MaxLogs)
        {
            _logs.RemoveAt(_logs.Count - 1);
        }
    }

    private static string GetString(JsonElement element, string name, string fallback)
    {
        return element.TryGetProperty(name, out var value) && value.ValueKind == JsonValueKind.String
            ? value.GetString() ?? fallback
            : fallback;
    }

    private static uint GetUInt(JsonElement element, string name, uint fallback)
    {
        return element.TryGetProperty(name, out var value) && value.TryGetUInt32(out var result) ? result : fallback;
    }

    private static double GetDouble(JsonElement element, string name)
    {
        return element.TryGetProperty(name, out var value) && value.TryGetDouble(out var result) ? result : 0.0;
    }

    protected override void OnClosed(EventArgs e)
    {
        StopReceiver();
        base.OnClosed(e);
    }

    private sealed record MotionSample(DateTime ReceivedAt, double Gyro, double Accel, double Jerk);
}
