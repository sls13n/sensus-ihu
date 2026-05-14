# CeFirewallManager

Small Windows Embedded CE 7 ARM firewall manager for the device BFE/WFP stack.

The tool logs to:

```text
\Temp\CeFirewallManager.log
```

## Commands

```text
CeFirewallManager.exe list
CeFirewallManager.exe clear all
CeFirewallManager.exe clear id 0x1000B
CeFirewallManager.exe add in tcp port 23 remote 198.18.32.1/32 if 5 name TelnetFromVCM
CeFirewallManager.exe add in tcp port 22 remote 198.18.32.1/32 if 5 name SshFromVCM
CeFirewallManager.exe add out udp port 53 remote 198.18.32.1/32 if 5 name DnsToVCM
CeFirewallManager.exe add in icmp if 5 name IcmpIn
CeFirewallManager.exe apply \Temp\firewall.conf
```

## Config File

The config file is plain ASCII, one command per line. Empty lines and lines starting with `#` are ignored.

```text
# open telnet and ssh from VCM
clear all
add in tcp port 22 remote 198.18.32.1/32 if 5 name SshFromVCM
add in tcp port 23 remote 198.18.32.1/32 if 5 name TelnetFromVCM
list
```

## Add Rule Semantics

- `in` uses `FWPM_LAYER_ALE_AUTH_RECV_ACCEPT_V4`.
- `out` uses `FWPM_LAYER_ALE_AUTH_CONNECT_V4`.
- `tcp` uses protocol 6.
- `udp` uses protocol 17.
- `icmp` uses protocol 1 and has no port condition.
- `port` means local port for `in`, remote port for `out`.
- `remote` is optional and accepts IPv4 or IPv4/prefix.
- `if` is optional interface index.
