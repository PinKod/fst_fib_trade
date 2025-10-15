#!/bin/bash

# DPDK Server Control Script
# Usage: ./server_control.sh {start|stop|status|restart|logs|monitor}

SCRIPT_DIR="$(cd "$(dirname "${BASH_SOURCE[0]}")" && pwd)"
BUILD_DIR="$SCRIPT_DIR/build"
SERVER_BINARY="$BUILD_DIR/src/server/fast_trade_server"
PID_FILE="/var/run/fast_trade_server.pid"
LOG_FILE="/var/log/fast_trade_server.log"
CONFIG_FILE="$SCRIPT_DIR/server.conf"

# Default Configuration (will be overridden by server.conf)
DPDK_CORES="0-3"
DPDK_MEMORY_CHANNELS="2"
DPDK_HUGEPAGE_DIR="/mnt/huge"
DPDK_SOCKET_MEM="64,0"
SERVER_INTERFACE="eth0"  # Default, should be updated in server.conf

# Colors for output
RED='\033[0;31m'
GREEN='\033[0;32m'
YELLOW='\033[1;33m'
BLUE='\033[0;34m'
NC='\033[0m' # No Color

# Function to detect network interfaces
detect_interfaces() {
    echo -e "${BLUE}Available network interfaces:${NC}"
    ip -o link show | awk -F': ' '{print $2}' | grep -v lo
    echo
}

# Function to detect available memory
detect_memory() {
    echo -e "${BLUE}System memory information:${NC}"
    grep -E "(MemTotal|HugePages_Total|HugePages_Free)" /proc/meminfo
    echo
}

# Load configuration if exists
if [[ -f "$CONFIG_FILE" ]]; then
    source "$CONFIG_FILE"
    echo -e "${BLUE}✓ Loaded configuration from $CONFIG_FILE${NC}"
else
    echo -e "${YELLOW}⚠ Configuration file not found: $CONFIG_FILE${NC}"
    echo -e "${YELLOW}Run '$0 config' to create one.${NC}"
fi

# Function to print status
print_status() {
    echo -e "${BLUE}=== Fast Trade DPDK Server Control ===${NC}"
    echo -e "Server binary: $SERVER_BINARY"
    echo -e "DPDK cores: $DPDK_CORES"
    echo -e "DPDK memory: ${DPDK_SOCKET_MEM}MB"
    echo -e "Interface: $SERVER_INTERFACE"
    echo -e "PID file: $PID_FILE"
    echo -e "Log file: $LOG_FILE"
    echo
}

# Function to check if server is running
is_server_running() {
    if [[ -f "$PID_FILE" ]]; then
        local pid=$(cat "$PID_FILE")
        if kill -0 "$pid" 2>/dev/null; then
            return 0 # running
        else
            # Remove stale PID file
            rm -f "$PID_FILE"
            return 1 # not running
        fi
    fi
    return 1 # not running
}

# Function to get server status
status() {
    print_status

    # Show system info first
    detect_memory
    detect_interfaces

    if is_server_running; then
        local pid=$(cat "$PID_FILE")
        echo -e "${GREEN}✓ Server is RUNNING (PID: $pid)${NC}"

        # Get additional process info
        if command -v ps >/dev/null 2>&1; then
            echo -e "\nProcess information:"
            ps -p "$pid" -o pid,ppid,user,%cpu,%mem,etime,cmd
        fi

        # Check DPDK status
        echo -e "\nDPDK Status:"
        if command -v dpdk-devbind.py >/dev/null 2>&1; then
            if dpdk-devbind.py --status | grep -q "drv=igb_uio"; then
                echo -e "${GREEN}✓ Network interfaces bound to DPDK${NC}"
            else
                echo -e "${YELLOW}⚠ No interfaces bound to DPDK${NC}"
            fi
        else
            echo -e "${YELLOW}⚠ dpdk-devbind.py not found${NC}"
        fi

    else
        echo -e "${RED}✗ Server is STOPPED${NC}"
    fi

    # Check if binary exists
    if [[ ! -f "$SERVER_BINARY" ]]; then
        echo -e "${RED}✗ Server binary not found: $SERVER_BINARY${NC}"
        echo -e "Run 'make' to build the server first."
    fi
}

# Function to setup DPDK environment
setup_dpdk_environment() {
    echo -e "${BLUE}Setting up DPDK environment...${NC}"

    # Load kernel modules
    echo -e "${YELLOW}Loading kernel modules...${NC}"
    sudo modprobe uio 2>/dev/null || echo -e "${YELLOW}⚠ Failed to load uio module${NC}"
    sudo modprobe igb_uio 2>/dev/null || echo -e "${YELLOW}⚠ Failed to load igb_uio module${NC}"

    # Configure hugepages - start with conservative amount
    echo -e "${YELLOW}Configuring hugepages...${NC}"
    local hugepage_size=64  # Start with 64 pages (128MB)
    echo $hugepage_size | sudo tee /sys/devices/system/node/node0/hugepages/hugepages-2048kB/nr_hugepages >/dev/null 2>&1

    # Check if hugepages were allocated
    local allocated=$(grep HugePages_Total /proc/meminfo | awk '{print $2}')
    if [[ $allocated -eq 0 ]]; then
        echo -e "${YELLOW}⚠ Could not allocate hugepages, trying with 32 pages...${NC}"
        echo 32 | sudo tee /sys/devices/system/node/node0/hugepages/hugepages-2048kB/nr_hugepages >/dev/null 2>&1
    fi

    # Mount hugepage directory if not mounted
    if ! mount | grep -q "$DPDK_HUGEPAGE_DIR"; then
        sudo mkdir -p "$DPDK_HUGEPAGE_DIR" 2>/dev/null
        sudo mount -t hugetlbfs nodev "$DPDK_HUGEPAGE_DIR" -o pagesize=2MB 2>/dev/null && \
        echo -e "${GREEN}✓ Hugepage directory mounted${NC}" || \
        echo -e "${YELLOW}⚠ Could not mount hugepage directory${NC}"
    fi

    # Bind network interface to DPDK only if it exists
    if ip link show "$SERVER_INTERFACE" >/dev/null 2>&1; then
        echo -e "${YELLOW}Binding interface $SERVER_INTERFACE to DPDK...${NC}"
        sudo ip link set dev "$SERVER_INTERFACE" down 2>/dev/null
        if sudo dpdk-devbind.py --bind=igb_uio "$SERVER_INTERFACE" 2>/dev/null; then
            echo -e "${GREEN}✓ Interface $SERVER_INTERFACE bound to DPDK${NC}"
        else
            echo -e "${YELLOW}⚠ Could not bind interface (might already be bound or no permissions)${NC}"
        fi
    else
        echo -e "${YELLOW}⚠ Interface $SERVER_INTERFACE not found - using virtual device${NC}"
        echo -e "${YELLOW}For production, update SERVER_INTERFACE in server.conf${NC}"
    fi

    # Show final hugepage status
    echo -e "\n${BLUE}Final Hugepage Status:${NC}"
    grep -E "(HugePages_Total|HugePages_Free|Hugepagesize)" /proc/meminfo
}

# Function to start server
start() {
    print_status

    # Show system info before starting
    detect_memory
    detect_interfaces

    if is_server_running; then
        local pid=$(cat "$PID_FILE")
        echo -e "${YELLOW}⚠ Server is already running (PID: $pid)${NC}"
        return 1
    fi

    if [[ ! -f "$SERVER_BINARY" ]]; then
        echo -e "${RED}✗ Server binary not found: $SERVER_BINARY${NC}"
        echo -e "Please build the server first:"
        echo -e "  mkdir -p build && cd build && cmake .. && make"
        return 1
    fi

    echo -e "${BLUE}Starting Fast Trade DPDK Server...${NC}"

    # Setup DPDK environment
    setup_dpdk_environment

    # Create log directory
    sudo mkdir -p "$(dirname "$LOG_FILE")" 2>/dev/null
    sudo touch "$LOG_FILE" 2>/dev/null
    sudo chmod 644 "$LOG_FILE" 2>/dev/null

    # Start the server
    echo -e "${GREEN}Starting server with DPDK arguments...${NC}"
    echo -e "Cores: $DPDK_CORES"
    echo -e "Memory: ${DPDK_SOCKET_MEM}MB, Channels: $DPDK_MEMORY_CHANNELS"

    # Run server in background and save PID
    echo -e "${YELLOW}Command: sudo $SERVER_BINARY -l $DPDK_CORES -n $DPDK_MEMORY_CHANNELS --socket-mem $DPDK_SOCKET_MEM --huge-dir $DPDK_HUGEPAGE_DIR --file-prefix=fast_trade${NC}"

    sudo nohup "$SERVER_BINARY" \
        -l "$DPDK_CORES" \
        -n "$DPDK_MEMORY_CHANNELS" \
        --socket-mem "$DPDK_SOCKET_MEM" \
        --huge-dir "$DPDK_HUGEPAGE_DIR" \
        --file-prefix="fast_trade" \
        >> "$LOG_FILE" 2>&1 &

    local server_pid=$!
    echo "$server_pid" | sudo tee "$PID_FILE" >/dev/null

    # Wait a moment and check if started successfully
    sleep 3

    if is_server_running; then
        echo -e "${GREEN}✓ Server started successfully (PID: $server_pid)${NC}"
        echo -e "${BLUE}Logs: $LOG_FILE${NC}"
        echo -e "${BLUE}To view logs: $0 logs${NC}"
        echo -e "${BLUE}To check status: $0 status${NC}"
    else
        echo -e "${RED}✗ Server failed to start${NC}"
        echo -e "${YELLOW}Check logs for details: $LOG_FILE${NC}"
        echo -e "${YELLOW}Last 10 lines of log:${NC}"
        sudo tail -10 "$LOG_FILE" 2>/dev/null || echo "Cannot read log file"
        sudo rm -f "$PID_FILE"
        return 1
    fi
}

# Function to stop server
stop() {
    print_status

    if ! is_server_running; then
        echo -e "${YELLOW}⚠ Server is not running${NC}"
        return 0
    fi

    local pid=$(cat "$PID_FILE")
    echo -e "${YELLOW}Stopping server (PID: $pid)...${NC}"

    # Send SIGTERM for graceful shutdown
    sudo kill -TERM "$pid" 2>/dev/null

    # Wait for process to exit
    local timeout=10
    local count=0
    while is_server_running && [[ $count -lt $timeout ]]; do
        sleep 1
        ((count++))
        echo -n "."
    done
    echo

    if is_server_running; then
        echo -e "${RED}✗ Server did not stop gracefully, forcing...${NC}"
        sudo kill -KILL "$pid" 2>/dev/null
        sleep 2
    fi

    if is_server_running; then
        echo -e "${RED}✗ Failed to stop server${NC}"
        return 1
    else
        sudo rm -f "$PID_FILE"
        echo -e "${GREEN}✓ Server stopped successfully${NC}"
    fi
}

# Function to show logs
logs() {
    if [[ ! -f "$LOG_FILE" ]]; then
        echo -e "${RED}✗ Log file not found: $LOG_FILE${NC}"
        return 1
    fi

    echo -e "${BLUE}=== Server Logs (last 50 lines) ===${NC}"
    echo -e "Full log: $LOG_FILE"
    echo
    sudo tail -50 "$LOG_FILE"
}

# Function to monitor server in real-time
monitor() {
    echo -e "${BLUE}=== Real-time Server Monitor ===${NC}"
    echo -e "Press Ctrl+C to exit"
    echo

    while true; do
        clear
        echo -e "${BLUE}=== Fast Trade Server Monitor - $(date) ===${NC}"
        echo

        # Server status
        if is_server_running; then
            local pid=$(cat "$PID_FILE")
            echo -e "${GREEN}✓ Server RUNNING (PID: $pid)${NC}"

            # Process stats
            if command -v ps >/dev/null 2>&1; then
                echo -e "\nProcess Stats:"
                ps -p "$pid" -o pid,ppid,user,%cpu,%mem,etime,cmd --no-headers
            fi

            # System stats
            echo -e "\nSystem Stats:"
            echo -e "CPU: $(top -bn1 | grep "Cpu(s)" | awk '{print $2}')% user, $(top -bn1 | grep "Cpu(s)" | awk '{print $4}')% system"
            echo -e "Memory: $(free -h | grep Mem | awk '{print $3 "/" $2}') used"

        else
            echo -e "${RED}✗ Server STOPPED${NC}"
        fi

        # Hugepage usage
        echo -e "\nHugepage Usage:"
        grep -E "(HugePages_Total|HugePages_Free)" /proc/meminfo

        sleep 2
    done
}

# Function to restart server
restart() {
    stop
    sleep 2
    start
}

# Function to create configuration file
create_config() {
    # Detect default interface
    DEFAULT_INTERFACE=$(ip route | grep default | awk '{print $5}' | head -1)
    if [[ -z "$DEFAULT_INTERFACE" ]]; then
        DEFAULT_INTERFACE="eth0"
    fi

    cat > "$CONFIG_FILE" << EOF
# DPDK Server Configuration
# This file is sourced by server_control.sh

# DPDK Configuration
DPDK_CORES="0-3"                    # Cores to use for DPDK (comma-separated list or range)
DPDK_MEMORY_CHANNELS="2"            # Number of memory channels
DPDK_HUGEPAGE_DIR="/mnt/huge"       # Hugepage directory
DPDK_SOCKET_MEM="64,0"              # Memory per socket in MB (socket0,socket1,...)

# Network Configuration - UPDATE THIS TO YOUR ACTUAL INTERFACE
SERVER_INTERFACE="$DEFAULT_INTERFACE"             # Detected: $DEFAULT_INTERFACE - UPDATE IF WRONG

# Paths (usually don't need to change)
BUILD_DIR="$SCRIPT_DIR/build"
SERVER_BINARY="$BUILD_DIR/src/server/fast_trade_server"
PID_FILE="/var/run/fast_trade_server.pid"
LOG_FILE="/var/log/fast_trade_server.log"

EOF
    echo -e "${GREEN}✓ Configuration file created: $CONFIG_FILE${NC}"
    echo -e "${YELLOW}Please edit SERVER_INTERFACE in the config file if needed.${NC}"
    echo -e "${BLUE}Available interfaces:${NC}"
    ip -o link show | awk -F': ' '{print $2}' | grep -v lo
}

# Main script logic
case "${1:-}" in
    start)
        start
        ;;
    stop)
        stop
        ;;
    restart)
        restart
        ;;
    status)
        status
        ;;
    logs)
        logs
        ;;
    monitor)
        monitor
        ;;
    config)
        create_config
        ;;
    *)
        echo -e "${BLUE}Fast Trade DPDK Server Control${NC}"
        echo
        echo "Usage: $0 {start|stop|restart|status|logs|monitor|config}"
        echo
        echo "Commands:"
        echo "  start   - Start the DPDK server"
        echo "  stop    - Stop the DPDK server"
        echo "  restart - Restart the DPDK server"
        echo "  status  - Show server status and system information"
        echo "  logs    - Show server logs"
        echo "  monitor - Real-time monitoring"
        echo "  config  - Create configuration file"
        echo
        echo "Examples:"
        echo "  $0 status   # Check system and server status"
        echo "  $0 config   # Create configuration file first"
        echo "  $0 start    # Start the server"
        echo "  $0 monitor  # Real-time monitoring"
        exit 1
        ;;
esac