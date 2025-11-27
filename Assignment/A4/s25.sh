#!/bin/bash

# Define backup directory paths
HOME_PATH="/home/$USER" # User's home directory
FULL_BUP="$HOME/home/backup/fbup" # Full backup destination
INCR_BUP="$HOME/home/backup/ibup" # Incremental backup destination
DIFF_BUP="$HOME/home/backup/dbup" # Differential backup destination
ISIZE_BUP="$HOME/home/backup/isbup" # Size-based backup destination
TEMP_PATH="$HOME/home/backup/temp" # Temporary files location
LOG_FILE="$HOME/home/backup/s25log.txt" # Log file location

# Timestamp files for tracking backup references
TIMESTAMP_FILE="$TEMP_PATH/last_full_backup" # Full backup timestamp
INCR1_TIMESTAMP_FILE="$TEMP_PATH/last_incr1_backup" # First incremental timestamp
INCR2_TIMESTAMP_FILE="$TEMP_PATH/last_incr2_backup" # Second incremental timestamp
DIFF_TIMESTAMP_FILE="$TEMP_PATH/last_diff_backup" # Differential backup timestamp
ISIZE_TIMESTAMP_FILE="$TEMP_PATH/last_isize_backup" # Size backup timestamp

# Logging helpers
timestamp() {
    date "+%a %d %b %Y %I:%M:%S %p %Z" # Format current date/time
}

log() {
    echo "$(timestamp) $1" >> "$LOG_FILE" # Write timestamped message to log
}

# Get next sequence number
get_next_sequence() {
    local dir="$1" # Directory to check
    local prefix="$2" # File prefix to look for
    local max=0 # Initialize maximum sequence number
    
    if [ ! -d "$dir" ]; then # Check if directory exists
        echo 1 
        return
    fi
    
    for file in "$dir"/${prefix}-*.tar; do # Loop through matching tar files
        [ -f "$file" ] || continue # Skip if not a file
        seq=$(basename "$file" | sed "s/${prefix}-\([0-9]*\)\.tar/\1/") # Extract sequence number
        if [[ "$seq" =~ ^[0-9]+$ ]] && [ "$seq" -gt "$max" ]; then # Check if valid number and greater than max
            max=$seq # Update maximum
        fi
    done
    echo $((max + 1)) # Return next sequence number
}

# Build find command based on extensions
build_find_command() {
    local base_path="$1" # Starting directory path
    local reference_file="$2" # File for -newer comparison
    local size_filter="$3" # Size filter parameter
    
    if [ $# -gt 3 ]; then # Check if extensions provided
        # Extensions provided
        shift 3 # Remove first 3 parameters
        find_cmd="find $base_path -type f \\(" # Start building find command
        first=true # Flag for first extension
        for ext in "$@"; do # Loop through extensions
            if [ "$first" = true ]; then
                find_cmd="$find_cmd -name '*$ext'" # Add first extension
                first=false # Set flag to false
            else
                find_cmd="$find_cmd -o -name '*$ext'" # Add additional extensions with OR
            fi
        done
        find_cmd="$find_cmd \\)" # Close extension group
    else
        # No extensions, find all files
        find_cmd="find $base_path -type f" # Find all files
    fi
    
    # Add newer condition if reference file exists
    if [ -n "$reference_file" ] && [ -f "$reference_file" ]; then # Check if reference file exists
        find_cmd="$find_cmd -newer $reference_file" # Add newer condition
    fi
    
    # Add size filter if specified
    if [ -n "$size_filter" ]; then # Check if size filter provided
        find_cmd="$find_cmd -size $size_filter" # Add size filter
    fi
    
    # Exclude backup directories
    find_cmd="$find_cmd ! -path '$HOME/home/backup/*' ! -path '$TEMP_PATH/*'" # Exclude backup paths
    
    echo "$find_cmd" # Return complete find command
}

# Create backup if files found
create_backup() {
    local step_name="$1" # Backup step description
    local backup_dir="$2" # Target backup directory
    local prefix="$3" # File prefix for tar archive
    local temp_file="$4" # Temporary file with file list
    local timestamp_file="$5" # Timestamp file to update
    
    if [ -s "$temp_file" ]; then # Check if temp file has content
        seq=$(get_next_sequence "$backup_dir" "$prefix") # Get next sequence number
        tar_name="${prefix}-${seq}.tar" # Build tar filename
        tar_path="$backup_dir/$tar_name" # Full path to tar file
        
        if tar -cf "$tar_path" -T "$temp_file" 2>/dev/null; then # Create tar archive from file list
            echo "Created $tar_name" # Success message
            log "$tar_name was created" # Log success
            
            # Update timestamp file if provided
            if [ -n "$timestamp_file" ]; then # Check if timestamp file specified
                date +%s > "$timestamp_file" # Write current timestamp
            fi
            return 0 # Success return code
        else
            echo "Error creating $tar_name" # Error message
            log "Error creating $tar_name" # Log error
            return 1 # Error return code
        fi
    else
        echo "No files found for $step_name" # No files message
        log "No files found - $step_name was not created" # Log no files
        return 2 # No files return code
    fi
}

# Setup directories
mkdir -p "$FULL_BUP" "$INCR_BUP" "$DIFF_BUP" "$ISIZE_BUP" "$TEMP_PATH" # Create all backup directories
touch "$LOG_FILE" # Create log file

echo "=== Backup System Started ===" # Startup message
echo "Backup directories created and log initialized" # Status message

# Main infinite loop
while true; do # Start infinite loop
    echo "" # Empty line for readability
    echo "--= Backup Cycle Started =---" # Cycle start message
    echo "Timestamp: $(timestamp)" # Show current timestamp
    echo "Extensions to include: $@" # Show file extensions to backup

    # --- Step 1: Full Backup (Always Created) ---
    echo "Step 1: Creating Full Backup..." # Step 1 message
    temp_file="$TEMP_PATH/fbup_temp.txt" # Temporary file for file list
    
    find_cmd=$(build_find_command "$HOME_PATH" "" "" "$@") # Build find command for all files
    eval "$find_cmd" > "$temp_file" 2>/dev/null # Execute find and save to temp file
    
    create_backup "Full Backup" "$FULL_BUP" "fbup" "$temp_file" "$TIMESTAMP_FILE" # Create full backup
    rm -f "$temp_file" # Clean up temp file
    
    echo "Waiting 2 minutes before Step 2..." # Wait message
    sleep 120 # Wait 2 minutes

    # --- Step 2: First Incremental Backup ---
    echo "Step 2: First Incremental Backup..." # Step 2 message
    temp_file="$TEMP_PATH/ibup1_temp.txt" # Temporary file for file list
    
    if [ -f "$TIMESTAMP_FILE" ]; then # Check if full backup timestamp exists
        find_cmd=$(build_find_command "$HOME_PATH" "$TIMESTAMP_FILE" "" "$@") # Build find command newer than full backup
        eval "$find_cmd" > "$temp_file" 2>/dev/null # Execute find and save to temp file
        
        create_backup "Incremental Step 2" "$INCR_BUP" "ibup" "$temp_file" "$INCR1_TIMESTAMP_FILE" # Create incremental backup
    else
        echo "No full backup timestamp reference" # Error message
        log "Error: Full backup reference missing (Step 2)" # Log error
    fi
    rm -f "$temp_file" # Clean up temp file
    
    echo "Waiting 2 minutes before Step 3..." # Wait message
    sleep 120 # Wait 2 minutes

    # --- Step 3: Second Incremental Backup ---
    echo "Step 3: Second Incremental Backup..." # Step 3 message
    temp_file="$TEMP_PATH/ibup2_temp.txt" # Temporary file for file list
    
    # Reference from Step 2 if it exists, otherwise from Step 1
    reference_file="$INCR1_TIMESTAMP_FILE" # Try step 2 reference first
    if [ ! -f "$reference_file" ]; then # Check if step 2 reference exists
        reference_file="$TIMESTAMP_FILE" # Fall back to step 1 reference
    fi
    
    if [ -f "$reference_file" ]; then # Check if reference file exists
        find_cmd=$(build_find_command "$HOME_PATH" "$reference_file" "" "$@") # Build find command newer than reference
        eval "$find_cmd" > "$temp_file" 2>/dev/null # Execute find and save to temp file
        
        create_backup "Incremental Step 3" "$INCR_BUP" "ibup" "$temp_file" "$INCR2_TIMESTAMP_FILE" # Create incremental backup
    else
        echo "No reference timestamp for Step 3" # Error message
        log "Error: No reference timestamp for Step 3" # Log error
    fi
    rm -f "$temp_file" # Clean up temp file
    
    echo "Waiting 2 minutes before Step 4..." # Wait message
    sleep 120 # Wait 2 minutes

    # --- Step 4: Differential Backup (relative to Step 1) ---
    echo "Step 4: Differential Backup..." # Step 4 message
    temp_file="$TEMP_PATH/dbup_temp.txt" # Temporary file for file list
    
    if [ -f "$TIMESTAMP_FILE" ]; then # Check if full backup timestamp exists
        find_cmd=$(build_find_command "$HOME_PATH" "$TIMESTAMP_FILE" "" "$@") # Build find command newer than full backup
        eval "$find_cmd" > "$temp_file" 2>/dev/null # Execute find and save to temp file
        
        create_backup "Differential Backup" "$DIFF_BUP" "dbup" "$temp_file" "$DIFF_TIMESTAMP_FILE" # Create differential backup
    else
        echo "No full backup reference for differential" # Error message
        log "Error: Missing full backup reference (Step 4)" # Log error
    fi
    rm -f "$temp_file" # Clean up temp file
    
    echo "Waiting 2 minutes before Step 5..." # Wait message
    sleep 120 # Wait 2 minutes

    # --- Step 5: Incremental-Size Backup (>40KB, relative to Step 4) ---
    echo "Step 5: Incremental-Size Backup (>40KB)..." # Step 5 message
    temp_file="$TEMP_PATH/isbup_temp.txt" # Temporary file for file list
    
    # Reference from Step 4 if it exists, otherwise from Step 1
    reference_file="$DIFF_TIMESTAMP_FILE" # Try step 4 reference first
    if [ ! -f "$reference_file" ]; then # Check if step 4 reference exists
        reference_file="$TIMESTAMP_FILE" # Fall back to step 1 reference
    fi
    
    if [ -f "$reference_file" ]; then # Check if reference file exists
        find_cmd=$(build_find_command "$HOME_PATH" "$reference_file" "+40k" "$@") # Build find command for files >40KB newer than reference
        eval "$find_cmd" > "$temp_file" 2>/dev/null # Execute find and save to temp file
        
        create_backup "Incremental-Size Backup" "$ISIZE_BUP" "isbup" "$temp_file" "$ISIZE_TIMESTAMP_FILE" # Create size-based backup
    else
        echo "No reference timestamp for ISBUP" # Error message
        log "Error: Missing reference timestamp for Step 5" # Log error
    fi
    rm -f "$temp_file" # Clean up temp file

    echo "Cleaning up temporary files..." # Cleanup message
    
    # Clean up all temporary files after each cycle
    rm -f "$TEMP_PATH"/*_temp.txt # Remove all temp files
    rm -f "$TEMP_PATH"/fbup_temp.txt # Remove full backup temp file
    rm -f "$TEMP_PATH"/ibup1_temp.txt # Remove incremental 1 temp file
    rm -f "$TEMP_PATH"/ibup2_temp.txt # Remove incremental 2 temp file
    rm -f "$TEMP_PATH"/dbup_temp.txt # Remove differential temp file
    rm -f "$TEMP_PATH"/isbup_temp.txt # Remove size backup temp file

    echo "" # Empty line for readability
    echo "--= Backup Cycle Complete =--" # Final cycle message
    echo "Next cycle starts in 2 minutes..." # Next cycle message
    sleep 120 # Wait 2 minutes before next cycle
done
