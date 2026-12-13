#/bin/sh

if [ -z "$1" ] || [ -z "$2" ] || [ -z "$3" ] || [ -z "$4"];then
echo "please input parameter"
exit 
fi

userName=$1
desktopFilename=$2
desktopFilepath=$3

dstPath=$4
#dstPath="/home/""$userName""/Desktop"
echo $userName
echo $desktopFilename
echo $desktopFilepath
echo $dstPath

if [ ! -e "$desktopFilepath" ];then
echo "file $desktopFilepath is not exit"
exit
fi

#sudo yes|cp $desktopFilepath  $dstPath
yes|cp "$desktopFilepath"  $dstPath
cd $dstPath

chown "$userName":"$userName" "$desktopFilename"
chmod +x "$desktopFilename"
