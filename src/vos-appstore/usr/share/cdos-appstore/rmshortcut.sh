#/bin/sh

if [ -z "$1" ] || [ -z "$2" ] || [ -z "$3" ];then
  echo "please input parameter"
  exit 
fi

userName=$1
desktopFilename=$2
desktopFilepath="$3/$2"

if [ -e "$desktopFilepath" ]; then
  rm $desktopFilepath
fi
