# CertCE - Certificate Management Tool for Windows CE 7

A lightweight console application for managing X.509 certificates on Windows CE 7 devices with ARM processors.

## Description

CertCE provides command-line certificate management capabilities for Windows CE 7 embedded devices, enabling import, export, listing, and deletion of certificates across system certificate stores.

## Features

- **List Certificate Stores** - Display all available certificate stores with certificate counts
- **List Certificates** - View certificates with filtering options:
  - Filter by subject (partial match)
  - Filter by issuer (partial match)
  - Filter by validity (show only valid certificates)
  - Support for all system stores (MY, ROOT, CA, etc.)
  - Support for CURRENT_USER and LOCAL_MACHINE locations
- **Show Certificate Details** - Display comprehensive certificate information:
  - Subject, Issuer, Serial Number, Thumbprint
  - Validity dates and status
  - Private key presence indicator
- **Import PFX Files** - Import certificates with private keys:
  - Password-protected PFX support
  - Imports full certificate chain
  - Optional exportable private key flag
- **Export to PFX** - Export certificates with full chain:
  - Includes private key if available
  - Includes complete certificate chain
  - Optional password protection
- **Delete Certificates** - Remove certificates from stores by thumbprint
- **Search/Filter** - Find certificates by subject or issuer

## Requirements

### Development Environment
- **Visual Studio 2008** with Platform Builder
- **Toradex CE 7.0 SDK** for Windows CE 7.0 development

### SDK Download
Download the Toradex CE 7.0 SDK from the official Toradex website:
- [Toradex Windows CE SDK Downloads](https://docs.toradex.com/102481)

After installation, the SDK should appear as a platform option in Visual Studio 2008.

### Target Platform
- Windows CE 7.0
- ARM v4I processor architecture

## Building

1. Open `certce.sln` in Visual Studio 2008
2. Select configuration: **Debug** or **Release**
3. Select platform: **Toradex_CE700 (ARMv4I)**
4. Build solution (F7)

Output executable: `Toradex_CE700 (ARMv4I)\Debug\certce.exe` or `Release\certce.exe`

## Usage

### Command Syntax
```
certce.exe [command] [options]
```

### Commands

#### List Available Stores
```cmd
certce.exe stores
```

#### List Certificates
```cmd
certce.exe list
certce.exe list -store ROOT -location LOCAL_MACHINE
certce.exe list -subject "Contoso" -valid
certce.exe list -issuer "VeriSign" -store CA
```

#### Show Certificate Details
```cmd
certce.exe show <thumbprint>
```

#### Import PFX File
```cmd
certce.exe import mycert.pfx -password secret123
certce.exe import cert.pfx -password pass -store MY -exportable
```

#### Export Certificate
```cmd
certce.exe export 1A2B3C4D5E6F... -output backup.pfx
certce.exe export ABC123... -output cert.pfx -password newpass
```

#### Delete Certificate
```cmd
certce.exe delete 1A2B3C4D5E6F... -store MY
certce.exe delete ABC123... -store ROOT -location LOCAL_MACHINE
```

### Options

**For list:**
- `-store <name>` - Certificate store (MY, ROOT, CA, etc.)
- `-location <loc>` - CURRENT_USER or LOCAL_MACHINE
- `-subject <text>` - Filter by subject (partial match)
- `-issuer <text>` - Filter by issuer (partial match)
- `-valid` - Show only valid certificates

**For import:**
- `-store <name>` - Target store (default: MY)
- `-location <loc>` - CURRENT_USER or LOCAL_MACHINE
- `-password <pwd>` - PFX password
- `-exportable` - Mark private key as exportable

**For export:**
- `-output <file>` - Output file path (default: cert_<thumbprint>.pfx)
- `-password <pwd>` - Password for exported PFX
- `-chain` - Include certificate chain (default: yes)

**For delete:**
- `-store <name>` - Certificate store (default: MY)
- `-location <loc>` - CURRENT_USER or LOCAL_MACHINE
